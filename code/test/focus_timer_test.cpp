// Host test for the timer state machine and the presence logic:
//   g++ -std=c++17 -I../focusdesk focus_timer_test.cpp && ./a.out
#include <cassert>
#include <cstdio>
#include <vector>

#include "focus_timer.h"
#include "presence_logic.h"

static std::vector<SessionEvent> events;
static void sink(const SessionEvent& e, void*) { events.push_back(e); }
static uint32_t rng() { return 0xABCD1234; }

static const TimerConfig kCfg{1000, 25, 5, 60, 5, 5, 15, 4, 6, true};  // 1 "minute" = 1 s
static const TimerConfig kManual{1000, 25, 5, 60, 5, 5, 15, 4, 6, false};  // waits for a press after breaks

int main() {
  // Length adjust clamps to the configured range.
  {
    FocusTimer t(kCfg, sink, nullptr, rng);
    t.onTurn(-10);
    assert(t.focusMinutes() == 5);
    t.onTurn(100);
    assert(t.focusMinutes() == 60);
  }

  // Full session: start, manual pause and resume, run to zero, break, next round starts itself.
  {
    events.clear();
    FocusTimer t(kCfg, sink, nullptr, rng);
    t.onTurn(-4);  // 5 min
    t.onShortPress(0);
    assert(t.mode() == Mode::Focus && events.back().type == EventType::Start);
    assert(events.back().plannedSec == 5);
    t.tick(2000);
    t.onShortPress(2000);
    assert(t.mode() == Mode::Paused && events.back().type == EventType::Pause);
    assert(events.back().reason == PauseReason::Manual && events.back().focusedSec == 2);
    t.tick(10000);  // paused time does not count
    assert(t.remainingMs() == 3000);
    t.onShortPress(10000);
    assert(t.mode() == Mode::Focus && events.back().type == EventType::Resume);
    t.tick(13000);
    assert(t.mode() == Mode::Break && t.takeAlert() == Alert::FocusDone);
    const SessionEvent& fin = events.back();
    assert(fin.type == EventType::Finish && fin.completed && fin.focusedSec == 5 && fin.seq == 3);
    assert(t.roundsDone() == 1);
    t.tick(13000 + 5000);
    assert(t.mode() == Mode::Focus && t.takeAlert() == Alert::BreakDone);
    assert(events.size() == 5 && events.back().type == EventType::Start);  // breaks are not synced
    assert(events.back().seq == 0);  // a new session
  }

  // Away pause credits back the absence timeout, then auto-resumes.
  {
    events.clear();
    FocusTimer t(kCfg, sink, nullptr, rng);
    t.onShortPress(0);
    t.onPresence(true, 10000, 10000);
    t.onPresence(false, 16000, 10000);  // left at 10 s, detected at 16 s
    assert(t.mode() == Mode::Paused && t.pauseReason() == PauseReason::Away);
    assert(events.back().focusedSec == 10 && t.remainingMs() == 15000);
    t.onPresence(true, 20000, 20000);
    assert(t.mode() == Mode::Focus && events.back().type == EventType::Resume);
    assert(events.back().reason == PauseReason::Away);
  }

  // Manual pause is not auto-resumed by presence; absence in a break is ignored.
  {
    FocusTimer t(kCfg, sink, nullptr, rng);
    t.onShortPress(0);
    t.onShortPress(1000);
    t.onPresence(true, 2000, 2000);
    assert(t.mode() == Mode::Paused);
    t.onShortPress(3000);
    t.tick(3000 + 24000);  // remaining 24 s of 25 min at 1 s/min
    assert(t.mode() == Mode::Break);
    t.onPresence(false, 28000, 0);
    assert(t.mode() == Mode::Break);
  }

  // Reset mid-session sends an incomplete finish; reset in a break sends nothing.
  {
    events.clear();
    FocusTimer t(kCfg, sink, nullptr, rng);
    t.onShortPress(0);
    t.onShortPress(1000);
    t.onLongPress(2000);
    assert(t.mode() == Mode::Idle && events.back().type == EventType::Finish);
    assert(!events.back().completed && events.back().focusedSec == 1);
    size_t n = events.size();
    t.onLongPress(3000);
    assert(events.size() == n);
  }

  // A set of 4 runs focus, short, focus, short, focus, short, focus, long, then idle.
  {
    events.clear();
    FocusTimer t(kCfg, sink, nullptr, rng);
    uint32_t now = 0;
    t.onShortPress(now);
    for (int i = 0; i < 4; i++) {
      assert(t.mode() == Mode::Focus);
      now += 25000;
      t.tick(now);
      assert(t.mode() == Mode::Break && t.roundsDone() == i + 1);
      assert(t.remainingMs() == (i == 3 ? 15000u : 5000u) && t.isLongBreak() == (i == 3));
      now += t.remainingMs();
      t.tick(now);
    }
    assert(t.mode() == Mode::Idle && t.takeAlert() == Alert::SetDone && t.roundsDone() == 0);
    assert(t.completedCount() == 4 && events.size() == 8);  // 4 starts + 4 finishes
  }

  // With autoNext off, each short break ends in idle and waits for a press.
  {
    FocusTimer t(kManual, sink, nullptr, rng);
    t.onShortPress(0);
    t.tick(25000);
    t.tick(30000);
    assert(t.mode() == Mode::Idle && t.roundsDone() == 1);
    t.onShortPress(30000);
    assert(t.mode() == Mode::Focus);
  }

  // Breaks button cycles rounds 1..6 at any time and decides when the long break comes.
  {
    FocusTimer t(kCfg, sink, nullptr, rng);
    assert(t.rounds() == 4);
    t.onRoundsButton();
    t.onRoundsButton();
    assert(t.rounds() == 6);
    t.onRoundsButton();
    assert(t.rounds() == 1);
    t.onRoundsButton();
    assert(t.rounds() == 2);
    t.onShortPress(0);
    t.onRoundsButton();  // 3 rounds, changed while running
    assert(t.rounds() == 3);
    t.tick(25000);
    assert(t.remainingMs() == 5000u);
    t.onRoundsButton(); t.onRoundsButton(); t.onRoundsButton(); t.onRoundsButton();  // 4, 5, 6, 1
    assert(t.rounds() == 1 && t.roundsDone() == 0);  // clamped into the new set
  }

  // Skip: in focus it ends early and takes the break; in a break it starts the next round; idle does nothing.
  {
    events.clear();
    FocusTimer t(kCfg, sink, nullptr, rng);
    assert(!t.onSkip(0));
    t.onShortPress(0);
    assert(t.onSkip(3000));
    assert(t.mode() == Mode::Break && !t.isLongBreak());
    assert(events.back().type == EventType::Finish && !events.back().completed && events.back().focusedSec == 3);
    assert(t.onSkip(4000));
    assert(t.mode() == Mode::Focus && events.back().type == EventType::Start && t.takeAlert() == Alert::None);
    t.onShortPress(5000);  // paused focus can be skipped too
    assert(t.onSkip(6000) && t.mode() == Mode::Break && t.roundsDone() == 2);
  }

  // Hold skip resets the set from anywhere.
  {
    FocusTimer t(kCfg, sink, nullptr, rng);
    t.onShortPress(0);
    t.onSkip(1000);
    t.onSkip(2000);
    t.onLongPress(3000);
    assert(t.mode() == Mode::Idle && t.roundsDone() == 0 && t.focusedMs() == 0);
  }

  // Knob while running adds or removes a minute, clamped to 1 min .. max.
  {
    FocusTimer t(kCfg, sink, nullptr, rng);
    t.onShortPress(0);
    t.onTurn(2);
    assert(t.remainingMs() == 27000 && t.focusMinutes() == 25);
    t.onTurn(-100);
    assert(t.remainingMs() == 1000);
    t.onTurn(1000);
    assert(t.remainingMs() == 60000);
    assert(t.fractionRemaining() <= 1.0f);
  }

  // ---- Presence logic (HC-SR04) ----

  // No echo means nobody. This is the classic bug: treating "no echo" as 0 cm,
  // which is less than 150, so the desk always looks occupied.
  {
    PresenceLogic p;
    p.begin(3, 150, 2, 10000, 0);
    assert(p.isPresent(0));  // assumed present at boot
    for (uint32_t t = 70; t <= 12000; t += 70) p.addReading(PresenceLogic::NO_ECHO, t);
    assert(!p.isPresent(12000) && !p.detecting());
  }

  // A person at 60 cm keeps it present; things past the max (a wall at 220 cm) don't count.
  {
    PresenceLogic p;
    p.begin(3, 150, 2, 10000, 0);
    p.addReading(60, 100);
    p.addReading(60, 170);
    assert(p.detecting() && p.lastSeenMs() == 170);
    for (uint32_t t = 240; t <= 20000; t += 70) p.addReading(220, t);
    assert(!p.isPresent(20000));
    p.addReading(2, 20070);  // closer than the min is noise
    p.addReading(2, 20140);
    assert(!p.isPresent(20140));
  }

  // One stray echo does not count as a person; two in a row do.
  {
    PresenceLogic p;
    p.begin(3, 150, 2, 10000, 0);
    p.addReading(80, 11000);
    p.addReading(PresenceLogic::NO_ECHO, 11070);
    assert(!p.isPresent(11070));
    p.addReading(80, 11140);
    p.addReading(80, 11210);
    assert(p.isPresent(11210) && p.lastSeenMs() == 11210);
  }

  // Whole thing with the test settings (1 s per minute, 10 s timeout), the way
  // loop() runs it: sit, leave, the timer pauses, come back, it resumes.
  {
    events.clear();
    FocusTimer t(kCfg, sink, nullptr, rng);
    PresenceLogic p;
    p.begin(3, 150, 2, 10000, 0);
    t.onTurn(7);  // 60 "minutes" = 60 s, enough room for the test
    p.markSeen(0);
    t.onShortPress(0);
    auto step = [&](uint32_t now, int32_t cm) {
      p.addReading(cm, now);
      t.onPresence(p.isPresent(now), now, p.lastSeenMs());
      t.tick(now);
    };
    uint32_t now = 0;
    for (; now <= 5000; now += 70) step(now, 65);          // sitting, 65 cm away
    uint32_t left = p.lastSeenMs();
    for (; now <= 14900; now += 70) step(now, PresenceLogic::NO_ECHO);  // walked off
    assert(t.mode() == Mode::Focus);                       // not 10 s yet
    for (; now <= 15500; now += 70) step(now, PresenceLogic::NO_ECHO);
    assert(t.mode() == Mode::Paused && t.pauseReason() == PauseReason::Away);
    assert(events.back().type == EventType::Pause && events.back().reason == PauseReason::Away);
    // The 10 s spent waiting out the timeout is given back: only time sitting counts.
    assert(t.focusedMs() == left && t.remainingMs() == 60000 - left);
    uint32_t frozen = t.remainingMs();
    for (; now <= 30000; now += 70) step(now, 210);        // still gone, sensor sees the far wall
    assert(t.mode() == Mode::Paused && t.remainingMs() == frozen);
    step(now, 70);
    assert(t.mode() == Mode::Paused);                      // one reading is not enough
    now += 70;
    step(now, 70);
    assert(t.mode() == Mode::Focus && events.back().type == EventType::Resume);
    assert(events.back().reason == PauseReason::Away);
    now += 3000;
    step(now, 70);
    assert(t.remainingMs() == frozen - 3000);              // counting again
  }

  // Manual pause stays paused when you walk away and come back.
  {
    FocusTimer t(kCfg, sink, nullptr, rng);
    PresenceLogic p;
    p.begin(3, 150, 2, 10000, 0);
    t.onShortPress(0);
    t.onShortPress(2000);  // pause by hand
    for (uint32_t now = 2000; now <= 20000; now += 70) {
      p.addReading(now < 15000 ? PresenceLogic::NO_ECHO : 60, now);
      t.onPresence(p.isPresent(now), now, p.lastSeenMs());
    }
    assert(t.mode() == Mode::Paused && t.pauseReason() == PauseReason::Manual);
  }

  std::puts("focus_timer: all tests passed");
  return 0;
}
