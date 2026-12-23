#pragma once
#include <Arduino.h>

#include "config.h"
#include "presence_logic.h"

// Quadrature decoder driven by pin-change interrupts on both channels.
class RotaryEncoder {
 public:
  void begin(uint8_t pinA, uint8_t pinB, int8_t stepsPerDetent, bool reverse) {
    pinA_ = pinA;
    pinB_ = pinB;
    stepsPerDetent_ = stepsPerDetent;
    reverse_ = reverse;
    pinMode(pinA_, INPUT_PULLUP);
    pinMode(pinB_, INPUT_PULLUP);
    state_ = readPins();
    attachInterruptArg(digitalPinToInterrupt(pinA_), isr, this, CHANGE);
    attachInterruptArg(digitalPinToInterrupt(pinB_), isr, this, CHANGE);
  }

  // Whole detents turned since the last call. Positive is clockwise.
  int32_t takeDetents() {
    portENTER_CRITICAL(&mux_);
    int32_t steps = steps_;
    int32_t detents = steps / stepsPerDetent_;
    steps_ = steps - detents * stepsPerDetent_;
    portEXIT_CRITICAL(&mux_);
    return reverse_ ? -detents : detents;
  }

 private:
  uint8_t readPins() const { return (digitalRead(pinA_) << 1) | digitalRead(pinB_); }

  static void IRAM_ATTR isr(void* arg) {
    // Index is (previous AB << 2) | current AB. Invalid transitions (bounce) count 0.
    static const int8_t kTable[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};
    RotaryEncoder* self = static_cast<RotaryEncoder*>(arg);
    uint8_t now = self->readPins();
    portENTER_CRITICAL_ISR(&self->mux_);
    self->steps_ += kTable[(self->state_ << 2) | now];
    self->state_ = now;
    portEXIT_CRITICAL_ISR(&self->mux_);
  }

  uint8_t pinA_ = 0, pinB_ = 0;
  int8_t stepsPerDetent_ = 4;
  bool reverse_ = false;
  volatile uint8_t state_ = 0;
  volatile int32_t steps_ = 0;
  portMUX_TYPE mux_ = portMUX_INITIALIZER_UNLOCKED;
};

enum class ButtonEvent : uint8_t { None, Short, Long };

// Active-low push button. Long fires while still held, short fires on release.
class Button {
 public:
  void begin(uint8_t pin, uint32_t debounceMs, uint32_t longPressMs) {
    pin_ = pin;
    debounceMs_ = debounceMs;
    longPressMs_ = longPressMs;
    pinMode(pin_, INPUT_PULLUP);
  }

  ButtonEvent poll(uint32_t now) {
    bool raw = digitalRead(pin_) == LOW;
    if (raw != lastRaw_) {
      lastRaw_ = raw;
      lastChangeMs_ = now;
    }
    if (now - lastChangeMs_ < debounceMs_) return ButtonEvent::None;

    if (raw != pressed_) {
      pressed_ = raw;
      if (pressed_) {
        pressedAtMs_ = now;
        longFired_ = false;
      } else if (!longFired_) {
        return ButtonEvent::Short;
      }
    } else if (pressed_ && !longFired_ && now - pressedAtMs_ >= longPressMs_) {
      longFired_ = true;
      return ButtonEvent::Long;
    }
    return ButtonEvent::None;
  }

 private:
  uint8_t pin_ = 0;
  uint32_t debounceMs_ = 30, longPressMs_ = 800;
  bool lastRaw_ = false, pressed_ = false, longFired_ = false;
  uint32_t lastChangeMs_ = 0, pressedAtMs_ = 0;
};

// HC-SR04 ultrasonic presence sensor, read without blocking.
//
// How the HC-SR04 works: a 10 microsecond HIGH pulse on TRIG makes it send a
// burst of 40 kHz sound. It then holds ECHO HIGH until the sound bounces back.
// Sound goes about 343 m/s, so every 58 microseconds of ECHO is 1 cm of
// distance (there and back again).
//
// Why not pulseIn()? pulseIn() waits, doing nothing, until ECHO goes LOW.
// With an empty desk that can be 30+ ms every time, and the knob, buttons,
// ring and display all freeze while it waits. Instead, an interrupt notes the
// time when ECHO goes HIGH and again when it goes LOW, and poll() just checks
// whether that has happened yet. loop() never stops.
//
// The decision "is someone there?" lives in PresenceLogic (presence_logic.h).
class Presence {
 public:
  void begin(uint8_t trigPin, uint8_t echoPin, uint32_t timeoutMs, uint32_t now) {
    trig_ = trigPin;
    echo_ = echoPin;
    pinMode(trig_, OUTPUT);
    digitalWrite(trig_, LOW);
    pinMode(echo_, INPUT);  // the 2k resistor to GND holds it LOW between pings
    logic_.begin(cfg::PRESENCE_MIN_CM, cfg::PRESENCE_MAX_CM, cfg::PRESENCE_HITS_NEEDED,
                 timeoutMs, now);
    attachInterruptArg(digitalPinToInterrupt(echo_), echoIsr, this, CHANGE);
  }

  // Call every loop. Starts a ping every PING_INTERVAL_MS and collects the answer.
  void poll(uint32_t now) {
    if (waiting_) {
      if (done_) {
        uint32_t widthUs = fallUs_ - riseUs_;
        logic_.addReading((int32_t)((widthUs + 29) / 58), now);
        waiting_ = false;
      } else if (micros() - pingUs_ > cfg::ECHO_TIMEOUT_US) {
        armed_ = false;
        logic_.addReading(PresenceLogic::NO_ECHO, now);  // nothing came back = nobody
        waiting_ = false;
      }
      return;
    }

    if (now - lastPingMs_ < cfg::PING_INTERVAL_MS) return;
    lastPingMs_ = now;

    // Some HC-SR04 copies hold ECHO HIGH for a long time when nothing comes
    // back. Don't ping again until it is LOW, and count this round as "nobody".
    if (digitalRead(echo_) == HIGH) {
      logic_.addReading(PresenceLogic::NO_ECHO, now);
      return;
    }

    rose_ = false;
    done_ = false;
    armed_ = true;
    digitalWrite(trig_, HIGH);
    delayMicroseconds(10);  // the only wait, and it's 10 microseconds
    digitalWrite(trig_, LOW);
    pingUs_ = micros();
    waiting_ = true;
  }

  // Touching the knob or a button proves presence even if the sensor missed it.
  void markSeen(uint32_t now) { logic_.markSeen(now); }

  bool isPresent(uint32_t now) const { return logic_.isPresent(now); }
  bool detecting() const { return logic_.detecting(); }
  int32_t lastCm() const { return logic_.lastCm(); }  // -1 = no echo
  uint32_t lastSeenMs() const { return logic_.lastSeenMs(); }

 private:
  static void IRAM_ATTR echoIsr(void* arg) {
    Presence* self = static_cast<Presence*>(arg);
    uint32_t t = micros();
    if (!self->armed_) return;
    if (digitalRead(self->echo_) == HIGH) {
      self->riseUs_ = t;
      self->rose_ = true;
    } else if (self->rose_) {
      self->fallUs_ = t;
      self->armed_ = false;
      self->done_ = true;  // set last, poll() reads the times after seeing this
    }
  }

  uint8_t trig_ = 0, echo_ = 0;
  PresenceLogic logic_;
  bool waiting_ = false;
  uint32_t pingUs_ = 0, lastPingMs_ = 0;
  volatile bool armed_ = false, rose_ = false, done_ = false;
  volatile uint32_t riseUs_ = 0, fallUs_ = 0;
};
