// FocusDesk firmware.
// Board: Seeed XIAO ESP32-C6 (Tools > Board > esp32 > XIAO_ESP32C6, Arduino core for ESP32 3.x).
// Libraries: Adafruit NeoPixel 1.12 or newer, TM1637 by Avishay Orpaz.
// Presence: HC-SR04 ultrasonic sensor (TRIG D6, ECHO D7 through a 1k/2k divider).
// Test mode vs final settings: one switch at the top of config.h.
//
// Controls (same as the interactive viewer):
//   knob turn   idle: session length in 5 min steps; running: +/- 1 min
//   knob press  start / pause / resume
//   SKIP        skip the break, or end focus early and take the break
//   hold SKIP   reset to idle and start a fresh set
//   BREAKS      rounds per set, 1..6, any time
// Rounds repeat with short breaks until the set is done, then a long break.
// Serial monitor at 115200 shows state and the sync JSON.

#include <esp_random.h>

#include "config.h"
#include "focus_timer.h"
#include "inputs.h"
#include "outputs.h"
#include "sync.h"

RotaryEncoder encoder;
Button button;
Button skipButton;  // the right-hand top button (BTN_START pin)
Button breaksButton;
Presence presence;
LedRing ring(pins::LED_DATA, cfg::LED_COUNT, cfg::LED_OFFSET);
TimeDisplay display(pins::DISP_CLK, pins::DISP_DIO);
Buzzer buzzer;
Sync syncer;  // not "sync": that name is taken by POSIX sync()

static void onTimerEvent(const SessionEvent& e, void*) { syncer.enqueue(e); }
static uint32_t hwRandom() { return esp_random(); }

FocusTimer timer(
    TimerConfig{cfg::MS_PER_MINUTE, cfg::FOCUS_MIN_DEFAULT, cfg::FOCUS_MIN_MIN, cfg::FOCUS_MIN_MAX,
                cfg::FOCUS_MIN_STEP, cfg::SHORT_BREAK_MIN, cfg::LONG_BREAK_MIN,
                cfg::LONG_BREAK_EVERY, cfg::ROUNDS_MAX, cfg::AUTO_NEXT},
    onTimerEvent, nullptr, hwRandom);

template <size_t N>
static void playMelody(const Buzzer::Note (&notes)[N], uint32_t now) {
  buzzer.play(notes, N, now);
}

static const char* modeName(Mode m) {
  switch (m) {
    case Mode::Idle: return "idle";
    case Mode::Focus: return "focus";
    case Mode::Break: return "break";
    case Mode::Paused: return "paused";
  }
  return "?";
}

static const char* reasonName(PauseReason r) {
  switch (r) {
    case PauseReason::Manual: return " (you pressed pause)";
    case PauseReason::Away: return " (nobody at the desk)";
    case PauseReason::None: break;
  }
  return "";
}

// One line per change, and one every LOG_EVERY_MS. Example:
// [state] focus len=25min rounds=4 left=812s focused=688s cm=64 near=1 present=1
//   cm      = last distance reading, -1 means no echo (nothing in front)
//   near    = the sensor sees something between PRESENCE_MIN_CM and PRESENCE_MAX_CM
//   present = near, or near less than ABSENCE_TIMEOUT_MS ago (this is what pauses the timer)
static void logState(uint32_t now) {
  static Mode lastMode = Mode::Idle;
  static uint16_t lastMin = 0;
  static bool lastPresent = true;
  static uint32_t lastLogMs = 0;
  bool present = presence.isPresent(now);
  bool changed = timer.mode() != lastMode || timer.focusMinutes() != lastMin || present != lastPresent;
  if (!changed && now - lastLogMs < cfg::LOG_EVERY_MS) return;
  lastMode = timer.mode();
  lastMin = timer.focusMinutes();
  lastPresent = present;
  lastLogMs = now;
  Serial.printf("[state] %s%s len=%umin rounds=%u left=%lus focused=%lus cm=%ld near=%d present=%d\n",
                modeName(timer.mode()), timer.mode() == Mode::Paused ? reasonName(timer.pauseReason()) : "",
                timer.focusMinutes(), timer.rounds(),
                (unsigned long)(timer.remainingMs() / 1000),
                (unsigned long)(timer.focusedMs() / 1000), (long)presence.lastCm(),
                presence.detecting(), present);
}

// True when a knob click should be ignored: idle and still at the default length.
static bool knobStartLocked() {
  return cfg::KNOB_START_NEEDS_TURN && timer.mode() == Mode::Idle &&
         timer.focusMinutes() == cfg::FOCUS_MIN_DEFAULT;
}

// Demo for the video (DEMO_PAUSE_ROUND_2 in config.h): a few seconds into
// round 2, pause by itself, then resume by itself 2 seconds later. Once per set.
static void demoPauseRound2(uint32_t now) {
  if (!cfg::DEMO_PAUSE_ROUND_2) return;
  static uint8_t step = 0;  // 0 waiting for round 2, 1 in round 2, 2 paused, 3 done
  static uint32_t stepMs = 0;
  if (timer.mode() == Mode::Idle) {  // new set (or reset): allow the demo again
    step = 0;
    return;
  }
  bool round2Focus = timer.mode() == Mode::Focus && timer.roundsDone() == 1;
  if (step == 0 && round2Focus) {
    step = 1;
    stepMs = now;
  } else if (step == 1 && round2Focus && now - stepMs >= cfg::DEMO_PAUSE_AFTER_MS) {
    timer.onShortPress(now);  // pause, same as pressing the knob
    Serial.println("[demo] round 2: auto pause");
    step = 2;
    stepMs = now;
  } else if (step == 2 && now - stepMs >= cfg::DEMO_PAUSE_LENGTH_MS) {
    if (timer.mode() == Mode::Paused) {
      timer.onShortPress(now);  // resume
      Serial.println("[demo] round 2: auto resume");
    }
    step = 3;
  }
}

static void handleSkip(ButtonEvent ev, uint32_t now) {
  if (ev == ButtonEvent::None) return;
  presence.markSeen(now);
  if (ev == ButtonEvent::Short) {
    if (timer.onSkip(now)) playMelody(melodies::kClick, now);
  } else {
    timer.onLongPress(now);
    playMelody(melodies::kReset, now);
  }
}

void setup() {
  Serial.begin(115200);
  uint32_t now = millis();
  encoder.begin(pins::ENC_A, pins::ENC_B, cfg::ENC_STEPS_PER_DETENT, cfg::ENC_REVERSE);
  button.begin(pins::ENC_SW, cfg::BUTTON_DEBOUNCE_MS, cfg::BUTTON_LONG_PRESS_MS);
  skipButton.begin(pins::BTN_START, cfg::BUTTON_DEBOUNCE_MS, cfg::BUTTON_LONG_PRESS_MS);
  breaksButton.begin(pins::BTN_BREAKS, cfg::BUTTON_DEBOUNCE_MS, cfg::BUTTON_LONG_PRESS_MS);
  presence.begin(pins::US_TRIG, pins::US_ECHO, cfg::ABSENCE_TIMEOUT_MS, now);
  ring.begin(cfg::LED_BRIGHTNESS);
  display.begin(cfg::DISP_BRIGHTNESS);
  buzzer.begin(pins::BUZZER);
  syncer.begin();
  Serial.printf("[boot] FocusDesk ready, %s: 1 focus minute = %lu ms, pause after %lu s away, presence %u-%u cm\n",
                FOCUSDESK_TEST_MODE ? "TEST MODE" : "final settings", (unsigned long)cfg::MS_PER_MINUTE,
                (unsigned long)(cfg::ABSENCE_TIMEOUT_MS / 1000), cfg::PRESENCE_MIN_CM, cfg::PRESENCE_MAX_CM);
}

void loop() {
  uint32_t now = millis();

  int32_t detents = encoder.takeDetents();
  if (detents) {
    presence.markSeen(now);
    timer.onTurn(detents);
    playMelody(melodies::kClick, now);
  }

  // Knob press: start / pause / resume. Holding the knob does nothing; reset is on SKIP.
  // KNOB_START_NEEDS_TURN: while idle at the default length, the click is ignored.
  if (button.poll(now) == ButtonEvent::Short && !knobStartLocked()) {
    presence.markSeen(now);
    timer.onShortPress(now);
    playMelody(melodies::kClick, now);
  }
  handleSkip(skipButton.poll(now), now);

  if (breaksButton.poll(now) == ButtonEvent::Short) {
    presence.markSeen(now);
    timer.onRoundsButton();
    display.showRounds(timer.rounds(), now);
    ring.showRounds(now);
    playMelody(melodies::kClick, now);
  }

  // Presence: ping the sensor, then tell the timer. The timer pauses itself
  // (reason Away) when present goes false during focus, and resumes itself
  // when present comes back. A manual pause is never resumed by presence.
  // Set PRESENCE_PAUSES_TIMER to false in config.h to turn this off.
  presence.poll(now);
  if (cfg::PRESENCE_PAUSES_TIMER) {
    timer.onPresence(presence.isPresent(now), now, presence.lastSeenMs());
  }
  timer.tick(now);
  demoPauseRound2(now);

  switch (timer.takeAlert()) {
    case Alert::FocusDone: playMelody(melodies::kFocusDone, now); break;
    case Alert::BreakDone: playMelody(melodies::kBreakDone, now); break;
    case Alert::SetDone: playMelody(melodies::kSetDone, now); break;
    case Alert::None: break;
  }

  ring.render(timer, now);
  display.render(timer, now);
  buzzer.poll(now);
  syncer.poll(now);
  logState(now);
}
