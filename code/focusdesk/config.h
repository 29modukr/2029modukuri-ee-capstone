#pragma once
#include <stdint.h>

// ============================================================================
//  TEST MODE SWITCH  (the only line you normally change)
//
//    1 = bench test: one focus "minute" lasts 1 second, and the timer pauses
//        after 10 seconds with nobody at the desk. Use this on the breadboard.
//    0 = finished clock: real minutes, pauses after 60 seconds away.
//
//  Change it, then upload again. Nothing else needs editing.
// ============================================================================
#define FOCUSDESK_TEST_MODE 0

// Pins for the Seeed XIAO ESP32-C6 (class board). XIAO pin label in each comment.
// GPIO 3 and 14 run the antenna switch, 9 is BOOT, 15 is the user LED: don't use them.
namespace pins {
constexpr uint8_t ENC_A = 2;        // D2
constexpr uint8_t ENC_B = 0;        // D0 (swapped with SW to match the build)
constexpr uint8_t ENC_SW = 1;       // D1 (swapped with B to match the build)
// HC-SR04 ultrasonic sensor (powered from 5V).
// ECHO is a 5 V signal, so it goes through the 1k / 2k divider before D7.
// D6 and D7 are the XIAO's hardware UART pins. That's fine as long as
// Tools > USB CDC On Boot is Enabled (Serial then uses USB, not these pins).
constexpr uint8_t US_TRIG = 16;     // D6
constexpr uint8_t US_ECHO = 17;     // D7, through the divider
constexpr uint8_t LED_DATA = 18;    // D10
constexpr uint8_t BUZZER = 19;      // D8
constexpr uint8_t DISP_CLK = 20;    // D9
constexpr uint8_t DISP_DIO = 21;    // D3
constexpr uint8_t BTN_START = 22;   // D4, SKIP button
constexpr uint8_t BTN_BREAKS = 23;  // D5
}  // namespace pins

namespace cfg {
#if FOCUSDESK_TEST_MODE
constexpr uint32_t MS_PER_MINUTE = 1000;        // 1 "minute" = 1 second
constexpr uint32_t ABSENCE_TIMEOUT_MS = 10000;  // pause after 10 s away
#else
constexpr uint32_t MS_PER_MINUTE = 60000;       // real minutes
constexpr uint32_t ABSENCE_TIMEOUT_MS = 60000;  // pause after 60 s away
#endif

constexpr uint16_t FOCUS_MIN_DEFAULT = 25;
constexpr uint16_t FOCUS_MIN_MIN = 5;
constexpr uint16_t FOCUS_MIN_MAX = 60;
constexpr uint16_t FOCUS_MIN_STEP = 5;
constexpr uint16_t SHORT_BREAK_MIN = 5;
constexpr uint16_t LONG_BREAK_MIN = 15;
constexpr uint8_t LONG_BREAK_EVERY = 4;  // default rounds per set; long break after the last
constexpr uint8_t ROUNDS_MAX = 6;        // breaks button cycles 1..ROUNDS_MAX
constexpr bool AUTO_NEXT = true;         // next round starts by itself after a short break

// ---- Knob start lock ----
// true = while idle, a knob click does NOT start the timer until you turn the
// knob away from FOCUS_MIN_DEFAULT (25). Turning can cause a stray click, so
// this stops accidental starts. Turn to e.g. 40, then click to start.
constexpr bool KNOB_START_NEEDS_TURN = false;

// ---- Demo for the video ----
// true = in round 2, the timer pauses by itself DEMO_PAUSE_AFTER_MS into the
// focus, then resumes by itself DEMO_PAUSE_LENGTH_MS later. Set false when done filming.
constexpr bool DEMO_PAUSE_ROUND_2 = false;
constexpr uint32_t DEMO_PAUSE_AFTER_MS = 3000;   // 3 s into round 2
constexpr uint32_t DEMO_PAUSE_LENGTH_MS = 2000;  // stays paused 2 s

// ---- Presence (HC-SR04) ----
// Should the sensor pause the focus timer when you leave the desk?
//   false = the timer never pauses on its own (only the knob pauses it).
//           The sensor still pings and prints cm= / near= in the Serial Monitor.
//   true  = pause after ABSENCE_TIMEOUT_MS with nobody seen, resume when you're back.
constexpr bool PRESENCE_PAUSES_TIMER = true;
// Something between MIN and MAX cm counts as "someone is at the desk".
// Readings closer than MIN are usually noise, so they are ignored.
// If the timer never pauses when you leave, the sensor is probably seeing
// your chair or the wall: open the Serial Monitor, read "cm=" with the desk
// empty, and set PRESENCE_MAX_CM below that number.
constexpr uint16_t PRESENCE_MIN_CM = 3;
constexpr uint16_t PRESENCE_MAX_CM = 150;
// This many in-range readings in a row are needed before it counts as you.
// One stray echo then can't keep the timer running forever.
constexpr uint8_t PRESENCE_HITS_NEEDED = 2;
// Time between pings. The HC-SR04 needs at least 60 ms so the last echo dies out.
constexpr uint32_t PING_INTERVAL_MS = 70;
// Give up waiting for an echo after this long (30 ms is about 5 m away).
constexpr uint32_t ECHO_TIMEOUT_US = 30000;

// EC11 encoders are usually 4 quadrature steps per detent; some are 2.
constexpr int8_t ENC_STEPS_PER_DETENT = 4;
constexpr bool ENC_REVERSE = false;

constexpr uint32_t BUTTON_DEBOUNCE_MS = 30;
constexpr uint32_t BUTTON_LONG_PRESS_MS = 800;  // hold skip this long to reset

constexpr uint8_t LED_COUNT = 24;
// 24 LEDs at 40/255 draw about 230 mA worst case, well under USB limits.
constexpr uint8_t LED_BRIGHTNESS = 40;
// Rotate so LED 0 of the arc sits at 12 o'clock in the enclosure.
constexpr uint8_t LED_OFFSET = 0;

constexpr uint8_t DISP_BRIGHTNESS = 3;  // TM1637, 0..7
constexpr uint32_t DISP_OVERLAY_MS = 2500;  // how long "b- 4" and the ring pips show after the breaks button

// Serial Monitor: print a [state] line this often (and on every change).
constexpr uint32_t LOG_EVERY_MS = FOCUSDESK_TEST_MODE ? 1000 : 5000;

constexpr const char* DEVICE_ID = "focusdesk-01";
constexpr uint8_t EVENT_QUEUE_LEN = 32;
}  // namespace cfg
