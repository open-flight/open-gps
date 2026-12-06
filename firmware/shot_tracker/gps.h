#pragma once
#include <Arduino.h>
#include "config.h"
#include "model.h"

// One navigation solution from the receiver.
struct GpsFix {
  bool ok = false;         // usable 2D/3D fix
  uint8_t fixType = 0;     // 0 none, 2 = 2D, 3 = 3D (u-blox numbering)
  uint8_t siv = 0;
  int32_t lat_e7 = 0, lon_e7 = 0;
  uint32_t hacc_mm = 0;
  uint32_t unix = 0;
  uint32_t atMs = 0;       // millis() when received
};

// GpsReceiver talks to the hardware: begin(port), present(), read(fix) returns true when a new
// solution arrived, and standby() before power-off. The board header names the driver.
#include BOARD_GPS_DRIVER

// Wraps the receiver. Call poll() every loop. Marking a point averages every good
// fix over GPS_MARK_WINDOW_MS, which noticeably tightens the position vs one fix.
class Gps {
 public:
  using Fix = GpsFix;

  bool begin() { return rx_.begin(BOARD_GPS_PORT); }
  bool present() const { return rx_.present(); }
  void standby() { rx_.standby(); }

  void poll() {
    Fix f;
    if (!rx_.read(f)) return;
    f.atMs = millis();
    last_ = f;
    if (marking_ && f.ok && f.hacc_mm <= GPS_MAX_GOOD_HACC_MM) {
      sumLat_ += f.lat_e7;
      sumLon_ += f.lon_e7;
      n_++;
      if (f.hacc_mm < bestAcc_) bestAcc_ = f.hacc_mm;
      if (f.siv > bestSiv_) bestSiv_ = f.siv;
      if (f.unix) lastUnix_ = f.unix;
    }
  }

  // Latest fix, treated as stale after 3 s.
  const Fix& fix() const { return last_; }
  bool hasFix() const { return last_.ok && millis() - last_.atMs < 3000; }

  // --- averaged marking ---
  void startMark() {
    marking_ = true; markStart_ = millis();
    sumLat_ = sumLon_ = 0; n_ = 0; bestAcc_ = UINT32_MAX; bestSiv_ = 0; lastUnix_ = 0;
  }
  bool marking() const { return marking_; }
  float markProgress() const { return min(1.0f, (millis() - markStart_) / (float)GPS_MARK_WINDOW_MS); }
  bool markDone() const { return marking_ && millis() - markStart_ >= GPS_MARK_WINDOW_MS; }
  // Ends the window. Returns true (and fills p) if enough good samples arrived.
  bool finishMark(GeoPoint& p) {
    marking_ = false;
    p = GeoPoint();
    if (n_ < GPS_MARK_MIN_SAMPLES) return false;
    p.lat_e7 = (int32_t)(sumLat_ / n_);
    p.lon_e7 = (int32_t)(sumLon_ / n_);
    p.hacc_dm = (uint16_t)min<uint32_t>(bestAcc_ / 100, 65535);
    p.siv = bestSiv_;
    p.valid = 1;
    p.unix = lastUnix_;
    return true;
  }
  void cancelMark() { marking_ = false; }

 private:
  GpsReceiver rx_;
  Fix last_;
  bool marking_ = false;
  uint32_t markStart_ = 0;
  int64_t sumLat_ = 0, sumLon_ = 0;
  uint16_t n_ = 0;
  uint32_t bestAcc_ = UINT32_MAX;
  uint8_t bestSiv_ = 0;
  uint32_t lastUnix_ = 0;
};
