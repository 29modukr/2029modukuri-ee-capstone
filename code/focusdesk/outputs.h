#pragma once
#include <Adafruit_NeoPixel.h>
#include <Arduino.h>
#include <TM1637Display.h>

#include "config.h"
#include "focus_timer.h"

// Shrinking arc for time left, color for mode.
class LedRing {
 public:
  LedRing(uint8_t pin, uint8_t count, uint8_t offset)
      : strip_(count, pin, NEO_GRB + NEO_KHZ800), count_(count), offset_(offset) {}

  void begin(uint8_t brightness) {
    strip_.begin();
    strip_.setBrightness(brightness);
    strip_.clear();
    strip_.show();
  }

  // Shows the set as pips for a moment: done = green, current = orange, ahead = dim.
  void showRounds(uint32_t now) { overlayUntilMs_ = now + cfg::DISP_OVERLAY_MS; }

  void render(const FocusTimer& t, uint32_t now) {
    if (now - lastRenderMs_ < 33) return;  // about 30 fps
    lastRenderMs_ = now;

    if ((int32_t)(now - overlayUntilMs_) < 0) {
      strip_.clear();
      for (uint8_t i = 0; i < t.rounds(); i++) {
        uint8_t idx = (uint8_t)((i * count_ + t.rounds() / 2) / t.rounds());
        uint32_t c = i < t.roundsDone() ? rgb(0, 200, 60) : i == t.roundsDone() ? rgb(255, 70, 10) : rgb(100, 60, 35);
        strip_.setPixelColor((idx + offset_) % count_, c);
      }
      strip_.show();
      return;
    }

    float level = t.fractionRemaining();
    uint32_t color;
    float scale = 1.0f;
    switch (t.mode()) {
      case Mode::Idle:
        // Show the selected length as a fraction of the maximum.
        level = (float)t.focusMinutes() / (float)cfg::FOCUS_MIN_MAX;
        color = rgb(255, 255, 255);
        scale = 0.35f;
        break;
      case Mode::Focus: color = rgb(255, 40, 0); break;
      case Mode::Break: color = rgb(0, 200, 60); break;
      case Mode::Paused:
      default:
        color = rgb(255, 140, 0);
        // Slow pulse: 2 s period.
        scale = 0.25f + 0.75f * (0.5f + 0.5f * sinf((now % 2000) * 2.0f * PI / 2000.0f));
        break;
    }

    // Lit LEDs, with the last one dimmed for a smooth countdown.
    float lit = level * count_;
    strip_.clear();
    for (uint8_t i = 0; i < count_; i++) {
      float f = lit - i;
      if (f <= 0) break;
      if (f > 1) f = 1;
      strip_.setPixelColor((i + offset_) % count_, dim(color, f * scale));
    }
    strip_.show();
  }

 private:
  static uint32_t rgb(uint8_t r, uint8_t g, uint8_t b) { return Adafruit_NeoPixel::Color(r, g, b); }

  static uint32_t dim(uint32_t c, float f) {
    uint8_t r = (c >> 16) & 0xFF, g = (c >> 8) & 0xFF, b = c & 0xFF;
    return rgb((uint8_t)(r * f), (uint8_t)(g * f), (uint8_t)(b * f));
  }

  Adafruit_NeoPixel strip_;
  uint8_t count_, offset_;
  uint32_t lastRenderMs_ = 0;
  uint32_t overlayUntilMs_ = 0;
};

// MM:SS on the TM1637 inside the ring. Idle shows the selected length,
// running shows time left, paused blinks.
class TimeDisplay {
 public:
  TimeDisplay(uint8_t clk, uint8_t dio) : tm_(clk, dio) {}

  void begin(uint8_t brightness) {
    tm_.setBrightness(brightness);
    tm_.clear();
  }

  // Shows "b- N" (rounds per set) for a moment, then normal rendering resumes.
  void showRounds(uint8_t n, uint32_t now) {
    const uint8_t seg[4] = {SEG_C | SEG_D | SEG_E | SEG_F | SEG_G, SEG_G, 0,
                            tm_.encodeDigit(n % 10)};
    tm_.setSegments(seg);
    overlayUntilMs_ = now + cfg::DISP_OVERLAY_MS;
    lastKey_ = UINT32_MAX;
  }

  void render(const FocusTimer& t, uint32_t now) {
    if ((int32_t)(now - overlayUntilMs_) < 0) return;

    // Scaled so test mode (MS_PER_MINUTE = 1000) still reads as minutes.
    uint32_t secs = t.mode() == Mode::Idle
                        ? (uint32_t)t.focusMinutes() * 60
                        : (t.remainingMs() * 60 + cfg::MS_PER_MINUTE - 1) / cfg::MS_PER_MINUTE;
    bool blank = t.mode() == Mode::Paused && (now / 500) % 2;

    // TM1637 writes are bit-banged, so only write when something changed.
    uint32_t key = secs * 2 + blank;
    if (key == lastKey_) return;
    lastKey_ = key;

    if (blank) {
      tm_.clear();
      return;
    }
    tm_.showNumberDecEx((int)((secs / 60) * 100 + secs % 60), 0b01000000, true);
  }

 private:
  TM1637Display tm_;
  uint32_t overlayUntilMs_ = 0;
  uint32_t lastKey_ = UINT32_MAX;
};

// Non-blocking melody player for a passive piezo.
class Buzzer {
 public:
  struct Note {
    uint16_t hz;  // 0 = rest
    uint16_t ms;
  };

  void begin(uint8_t pin) {
    pin_ = pin;
    pinMode(pin_, OUTPUT);
    noTone(pin_);
  }

  void play(const Note* notes, uint8_t len, uint32_t now) {
    notes_ = notes;
    len_ = len;
    idx_ = 0;
    startNote(now);
  }

  void poll(uint32_t now) {
    if (!notes_ || now - noteStartMs_ < notes_[idx_].ms) return;
    if (++idx_ >= len_) {
      noTone(pin_);
      notes_ = nullptr;
      return;
    }
    startNote(now);
  }

 private:
  void startNote(uint32_t now) {
    noteStartMs_ = now;
    if (notes_[idx_].hz) tone(pin_, notes_[idx_].hz);
    else noTone(pin_);
  }

  uint8_t pin_ = 0;
  const Note* notes_ = nullptr;
  uint8_t len_ = 0, idx_ = 0;
  uint32_t noteStartMs_ = 0;
};

namespace melodies {
// Rising: focus done, take a break.
constexpr Buzzer::Note kFocusDone[] = {{880, 150}, {0, 60}, {1175, 150}, {0, 60}, {1568, 300}};
// Falling: break over, back to work.
constexpr Buzzer::Note kBreakDone[] = {{1568, 150}, {0, 60}, {1175, 150}, {0, 60}, {880, 300}};
constexpr Buzzer::Note kClick[] = {{2000, 15}};
// Two low notes: reset to idle.
constexpr Buzzer::Note kReset[] = {{660, 70}, {0, 30}, {440, 120}};
// Long rise: the whole set is done.
constexpr Buzzer::Note kSetDone[] = {{880, 120}, {0, 40}, {1175, 120}, {0, 40}, {1568, 120}, {0, 40}, {1760, 360}};
}  // namespace melodies
