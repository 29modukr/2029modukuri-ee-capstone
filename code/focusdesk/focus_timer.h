#pragma once
// Timer state machine. Pure logic with no Arduino dependencies, so it can be
// unit tested on a laptop (see ../test/focus_timer_test.cpp).
#include <stdint.h>

enum class Mode : uint8_t { Idle, Focus, Break, Paused };
enum class PauseReason : uint8_t { None, Manual, Away };
enum class EventType : uint8_t { Start, Pause, Resume, Finish };
enum class Alert : uint8_t { None, FocusDone, BreakDone, SetDone };

// Only focus sessions are synced; breaks stay on the device.
struct SessionEvent {
  EventType type;
  uint32_t sessionId;
  uint16_t seq;  // per session, starts at 0; the server dedupes on it
  uint32_t plannedSec;
  uint32_t focusedSec;
  bool completed;  // finish only: true = ran to zero, false = reset early
  PauseReason reason;  // pause and resume only
  uint32_t atMs;  // millis() when it happened
};

using EventSink = void (*)(const SessionEvent&, void* ctx);
using RandomFn = uint32_t (*)();

struct TimerConfig {
  uint32_t msPerMinute;
  uint16_t focusMinDefault, focusMinMin, focusMinMax, focusMinStep;
  uint16_t shortBreakMin, longBreakMin;
  uint8_t longBreakEvery;  // default rounds per set
  uint8_t roundsMax;       // breaks button cycles 1..roundsMax
  bool autoNext;           // after a short break, start the next round without a press
};

class FocusTimer {
 public:
  FocusTimer(const TimerConfig& cfg, EventSink sink, void* sinkCtx, RandomFn rng)
      : cfg_(cfg),
        sink_(sink),
        sinkCtx_(sinkCtx),
        rng_(rng),
        focusMin_(cfg.focusMinDefault),
        rounds_(cfg.longBreakEvery) {}

  // Idle: set the session length in steps. Running or paused: add or remove
  // one minute per detent from the current run (never below one minute).
  void onTurn(int32_t detents) {
    if (detents == 0) return;
    if (mode_ == Mode::Idle) {
      int32_t next = (int32_t)focusMin_ + detents * (int32_t)cfg_.focusMinStep;
      if (next < cfg_.focusMinMin) next = cfg_.focusMinMin;
      if (next > cfg_.focusMinMax) next = cfg_.focusMinMax;
      focusMin_ = (uint16_t)next;
      return;
    }
    int64_t next = (int64_t)remainingMs_ + (int64_t)detents * cfg_.msPerMinute;
    int64_t lo = cfg_.msPerMinute, hi = (int64_t)cfg_.focusMinMax * cfg_.msPerMinute;
    if (next < lo) next = lo;
    if (next > hi) next = hi;
    int64_t total = (int64_t)totalMs_ + (next - (int64_t)remainingMs_);
    remainingMs_ = (uint32_t)next;
    totalMs_ = total < next ? (uint32_t)next : (uint32_t)total;
  }

  // Breaks button: rounds per set (the long break comes after the last one).
  // Works at any time; cycles 1..roundsMax. Rounds already done stay done.
  void onRoundsButton() {
    rounds_ = rounds_ >= cfg_.roundsMax ? 1 : rounds_ + 1;
    if (!longBreak_ && setPos_ >= rounds_) setPos_ = rounds_ - 1;
  }

  // Knob press. Idle: start. Running: pause. Paused: resume.
  void onShortPress(uint32_t now) {
    tick(now);
    switch (mode_) {
      case Mode::Idle: startFocus(now); break;
      case Mode::Focus:
      case Mode::Break: pause(now, PauseReason::Manual); break;
      case Mode::Paused: resume(now); break;
    }
  }

  // Skip button. In a break: start the next round now. In focus: end it early
  // (sent as an incomplete finish) and take the break. Idle: nothing.
  // Returns false when there was nothing to skip.
  bool onSkip(uint32_t now) {
    tick(now);
    Mode from = mode_ == Mode::Paused ? pausedFrom_ : mode_;
    if (from == Mode::Break) {
      endBreak(now, true);
      return true;
    }
    if (from == Mode::Focus) {
      emit(EventType::Finish, now, false, PauseReason::None);
      toBreak(now);
      return true;
    }
    return false;
  }

  // Hold the skip button: back to idle from anywhere and start a fresh set.
  // A focus session cut short is sent as an incomplete finish.
  void onLongPress(uint32_t now) {
    tick(now);
    if (inFocusSession()) emit(EventType::Finish, now, false, PauseReason::None);
    mode_ = Mode::Idle;
    pauseReason_ = PauseReason::None;
    setPos_ = 0;
    longBreak_ = false;
    focusedMs_ = 0;
  }

  // Call every loop. leftAtMs is when presence was last seen, so the time
  // spent waiting out the absence timeout is not counted as focus.
  void onPresence(bool present, uint32_t now, uint32_t leftAtMs) {
    tick(now);
    if (!present && mode_ == Mode::Focus) {
      uint32_t from = leftAtMs > runStartMs_ ? leftAtMs : runStartMs_;
      uint32_t credit = now - from;
      if (credit > focusedMs_) credit = focusedMs_;
      focusedMs_ -= credit;
      remainingMs_ += credit;
      pause(now, PauseReason::Away);
    } else if (present && mode_ == Mode::Paused && pauseReason_ == PauseReason::Away) {
      resume(now);
    }
  }

  void tick(uint32_t now) {
    if (mode_ != Mode::Focus && mode_ != Mode::Break) {
      lastTickMs_ = now;
      return;
    }
    uint32_t elapsed = now - lastTickMs_;
    lastTickMs_ = now;
    if (elapsed > remainingMs_) elapsed = remainingMs_;
    remainingMs_ -= elapsed;
    if (mode_ == Mode::Focus) focusedMs_ += elapsed;
    if (remainingMs_ > 0) return;

    if (mode_ == Mode::Focus) {
      emit(EventType::Finish, now, true, PauseReason::None);
      completedCount_++;
      toBreak(now);
      alert_ = Alert::FocusDone;
    } else {
      endBreak(now, false);
    }
  }

  // Returns and clears the pending alert.
  Alert takeAlert() {
    Alert a = alert_;
    alert_ = Alert::None;
    return a;
  }

  Mode mode() const { return mode_; }
  Mode pausedFrom() const { return pausedFrom_; }
  PauseReason pauseReason() const { return pauseReason_; }
  uint16_t focusMinutes() const { return focusMin_; }
  uint32_t remainingMs() const { return remainingMs_; }
  uint32_t focusedMs() const { return focusedMs_; }
  uint32_t completedCount() const { return completedCount_; }
  uint8_t rounds() const { return rounds_; }
  uint8_t roundsDone() const { return setPos_; }  // rounds finished in this set
  bool isLongBreak() const { return longBreak_; }

  // 0..1 of the current run left; 1 while idle.
  float fractionRemaining() const {
    if (mode_ == Mode::Idle || totalMs_ == 0) return 1.0f;
    return (float)remainingMs_ / (float)totalMs_;
  }

 private:
  uint32_t minutes(uint16_t m) const { return (uint32_t)m * cfg_.msPerMinute; }

  bool inFocusSession() const {
    return mode_ == Mode::Focus || (mode_ == Mode::Paused && pausedFrom_ == Mode::Focus);
  }

  // Rounds finished in the set decide which break comes next.
  void toBreak(uint32_t now) {
    setPos_++;
    longBreak_ = setPos_ >= rounds_;
    totalMs_ = minutes(longBreak_ ? cfg_.longBreakMin : cfg_.shortBreakMin);
    remainingMs_ = totalMs_;
    mode_ = Mode::Break;
    pauseReason_ = PauseReason::None;
    lastTickMs_ = now;
    runStartMs_ = now;
  }

  // After the long break the set is done. After a short break the next round
  // starts by itself (or waits for a press if autoNext is off).
  void endBreak(uint32_t now, bool skipped) {
    if (longBreak_) {
      setPos_ = 0;
      longBreak_ = false;
      mode_ = Mode::Idle;
      if (!skipped) alert_ = Alert::SetDone;
      return;
    }
    if (!skipped) alert_ = Alert::BreakDone;
    if (cfg_.autoNext || skipped) {
      startFocus(now);
    } else {
      mode_ = Mode::Idle;
    }
  }

  void startFocus(uint32_t now) {
    sessionId_ = rng_();
    seq_ = 0;
    totalMs_ = minutes(focusMin_);
    remainingMs_ = totalMs_;
    focusedMs_ = 0;
    mode_ = Mode::Focus;
    pauseReason_ = PauseReason::None;
    longBreak_ = false;
    lastTickMs_ = now;
    runStartMs_ = now;
    emit(EventType::Start, now, false, PauseReason::None);
  }

  void pause(uint32_t now, PauseReason reason) {
    pausedFrom_ = mode_;
    pauseReason_ = reason;
    mode_ = Mode::Paused;
    if (pausedFrom_ == Mode::Focus) emit(EventType::Pause, now, false, reason);
  }

  void resume(uint32_t now) {
    PauseReason reason = pauseReason_;
    mode_ = pausedFrom_;
    pauseReason_ = PauseReason::None;
    lastTickMs_ = now;
    runStartMs_ = now;
    if (mode_ == Mode::Focus) emit(EventType::Resume, now, false, reason);
  }

  void emit(EventType type, uint32_t now, bool completed, PauseReason reason) {
    if (!sink_) return;
    SessionEvent e{type, sessionId_, seq_++, totalMsForFocus() / 1000, focusedMs_ / 1000, completed,
                   reason, now};
    sink_(e, sinkCtx_);
  }

  // planned_sec always refers to the focus length, even after a break starts.
  uint32_t totalMsForFocus() const { return minutes(focusMin_); }

  TimerConfig cfg_;
  EventSink sink_;
  void* sinkCtx_;
  RandomFn rng_;

  Mode mode_ = Mode::Idle;
  Mode pausedFrom_ = Mode::Idle;
  PauseReason pauseReason_ = PauseReason::None;
  Alert alert_ = Alert::None;

  uint16_t focusMin_;
  uint8_t rounds_;
  uint32_t totalMs_ = 0;
  uint32_t remainingMs_ = 0;
  uint32_t focusedMs_ = 0;
  uint32_t lastTickMs_ = 0;
  uint32_t runStartMs_ = 0;
  uint32_t completedCount_ = 0;
  uint8_t setPos_ = 0;      // rounds finished in the current set
  bool longBreak_ = false;

  uint32_t sessionId_ = 0;
  uint16_t seq_ = 0;
};
