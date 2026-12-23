#pragma once
// Event queue and sync. Week 1: events are printed as the exact JSON the
// platform expects. Week 2: replace sendOne() with an HTTPS POST.
#include <Arduino.h>

#include "config.h"
#include "focus_timer.h"

class EventQueue {
 public:
  // Drops the oldest event when full so the newest state always gets through.
  void push(const SessionEvent& e) {
    if (count_ == cfg::EVENT_QUEUE_LEN) {
      head_ = (head_ + 1) % cfg::EVENT_QUEUE_LEN;
      count_--;
    }
    buf_[(head_ + count_) % cfg::EVENT_QUEUE_LEN] = e;
    count_++;
  }
  bool empty() const { return count_ == 0; }
  const SessionEvent& front() const { return buf_[head_]; }
  void pop() {
    if (!count_) return;
    head_ = (head_ + 1) % cfg::EVENT_QUEUE_LEN;
    count_--;
  }

 private:
  SessionEvent buf_[cfg::EVENT_QUEUE_LEN];
  uint8_t head_ = 0, count_ = 0;
};

inline const char* eventTypeName(EventType t) {
  switch (t) {
    case EventType::Start: return "start";
    case EventType::Pause: return "pause";
    case EventType::Resume: return "resume";
    case EventType::Finish: return "finish";
  }
  return "unknown";
}

// Writes the request body into out. age_ms lets the server reconstruct when the
// event happened even if it sat in the queue during a Wi-Fi outage.
inline size_t formatEventJson(const SessionEvent& e, uint32_t now, char* out, size_t len) {
  const char* reason = e.reason == PauseReason::Away     ? "\"away\""
                       : e.reason == PauseReason::Manual ? "\"manual\""
                                                         : "null";
  int n = snprintf(out, len,
                   "{\"device_id\":\"%s\",\"session_id\":\"%08lx\",\"seq\":%u,\"type\":\"%s\","
                   "\"planned_sec\":%lu,\"focused_sec\":%lu,\"completed\":%s,\"reason\":%s,"
                   "\"age_ms\":%lu}",
                   cfg::DEVICE_ID, (unsigned long)e.sessionId, (unsigned)e.seq,
                   eventTypeName(e.type), (unsigned long)e.plannedSec,
                   (unsigned long)e.focusedSec, e.completed ? "true" : "false", reason,
                   (unsigned long)(now - e.atMs));
  return (n < 0 || (size_t)n >= len) ? 0 : (size_t)n;
}

class Sync {
 public:
  void begin() {}

  void enqueue(const SessionEvent& e) { queue_.push(e); }

  // Sends at most one event per call so the UI loop never stalls for long.
  // On failure the event stays queued and is retried after a backoff.
  void poll(uint32_t now) {
    if (queue_.empty() || (int32_t)(now - retryAtMs_) < 0) return;  // wrap-safe
    if (sendOne(queue_.front(), now)) {
      queue_.pop();
      backoffMs_ = 0;
    } else {
      backoffMs_ = backoffMs_ == 0 ? 1000 : (backoffMs_ >= 30000 ? 60000 : backoffMs_ * 2);
      retryAtMs_ = now + backoffMs_;
    }
  }

 private:
  bool sendOne(const SessionEvent& e, uint32_t now) {
    char body[256];
    if (!formatEventJson(e, now, body, sizeof(body))) return true;  // unformattable, drop it
    Serial.printf("[sync] POST %s\n", body);
    // Week 2: WiFi.status() check, WiFiClientSecure + HTTPClient POST with
    // "Authorization: Bearer <token>" from secrets.h. Return true on 2xx
    // (including duplicates), true on 4xx other than 401/429 (retrying will not
    // help), false otherwise.
    return true;
  }

  EventQueue queue_;
  uint32_t retryAtMs_ = 0;
  uint32_t backoffMs_ = 0;
};
