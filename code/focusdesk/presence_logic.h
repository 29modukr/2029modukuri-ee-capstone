#pragma once
// Decides "is someone at the desk?" from HC-SR04 distance readings.
// Pure logic with no Arduino code, so it can be tested on a laptop
// (see ../test/focus_timer_test.cpp). inputs.h does the actual pinging.
#include <stdint.h>

class PresenceLogic {
 public:
  // NO_ECHO is what a reading is when the sensor heard nothing back in time.
  static constexpr int32_t NO_ECHO = -1;

  void begin(uint16_t minCm, uint16_t maxCm, uint8_t hitsNeeded, uint32_t timeoutMs,
             uint32_t now) {
    minCm_ = minCm;
    maxCm_ = maxCm;
    hitsNeeded_ = hitsNeeded ? hitsNeeded : 1;
    timeoutMs_ = timeoutMs;
    hits_ = 0;
    lastCm_ = NO_ECHO;
    lastSeenMs_ = now;  // assume present at boot
  }

  // Feed one reading in cm, or NO_ECHO.
  //
  // The important rule: NO_ECHO is "nobody", not "something at 0 cm".
  // With an empty desk the sound often never comes back, and code that
  // stores 0 for that and then tests "distance < 150" thinks someone is
  // sitting there forever, so the timer never pauses.
  void addReading(int32_t cm, uint32_t now) {
    lastCm_ = cm;
    bool inRange = cm != NO_ECHO && cm >= (int32_t)minCm_ && cm <= (int32_t)maxCm_;
    if (!inRange) {
      hits_ = 0;
      return;
    }
    if (hits_ < 255) hits_++;
    if (hits_ >= hitsNeeded_) lastSeenMs_ = now;
  }

  // Touching the knob or a button proves you're there even if the sensor missed you.
  void markSeen(uint32_t now) { lastSeenMs_ = now; }

  // Present until nobody has been seen for timeoutMs.
  bool isPresent(uint32_t now) const { return now - lastSeenMs_ < timeoutMs_; }
  // True right now if the latest readings see someone (before the timeout).
  bool detecting() const { return hits_ >= hitsNeeded_; }
  int32_t lastCm() const { return lastCm_; }
  uint32_t lastSeenMs() const { return lastSeenMs_; }

 private:
  uint16_t minCm_ = 3, maxCm_ = 150;
  uint8_t hitsNeeded_ = 2, hits_ = 0;
  uint32_t timeoutMs_ = 60000;
  int32_t lastCm_ = NO_ECHO;
  uint32_t lastSeenMs_ = 0;
};
