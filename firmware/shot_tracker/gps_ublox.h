#pragma once
#include <Arduino.h>
#include "config.h"
#include <Wire.h>
#include <SparkFun_u-blox_GNSS_v3.h>

// GpsFix comes from gps.h, which includes this file when the board header names it.

// The u-blox library reads the module's "bytes waiting" count (registers 0xFD/0xFE)
// and then reads that many bytes. Now and then the count comes back corrupted (the
// library notes this too) as tens of thousands of bytes, and reading them all ties up
// the loop for about a second at 400 kHz: no dial, no clicks, no redraw, plus checksum
// errors from parsing the junk. Real backlogs are ~100 bytes per fix, so clamp the
// count. A genuine large backlog still drains, just over a few polls.
constexpr uint16_t GPS_MAX_READ_BYTES = 512;

class ClampedI2C : public SparkFun_UBLOX_GNSS::SfeI2C {
 public:
  uint16_t available() override {
    uint16_t n = SfeI2C::available();
    return n > GPS_MAX_READ_BYTES ? GPS_MAX_READ_BYTES : n;
  }
};

class Gnss : public DevUBLOXGNSS {
 public:
  Gnss() { _commType = COMM_TYPE_I2C; }
  bool begin(TwoWire& wire) {
    setCommunicationBus(bus_);
    bus_.init(wire, kUBLOXGNSSDefaultAddress);
    return init(kUBLOXGNSSDefaultMaxWait, false);
  }

 private:
  ClampedI2C bus_;
};

// SparkFun NEO-M9N over Qwiic, UBX with auto-PVT.
class GpsReceiver {
 public:
  bool begin(TwoWire& wire) {
    for (int i = 0; i < 5 && !present_; i++) {
      present_ = gnss_.begin(wire);
      if (!present_) delay(200);
    }
    if (!present_) return false;
    gnss_.setI2COutput(COM_TYPE_UBX);
    gnss_.setNavigationFrequency(GPS_NAV_HZ);
    gnss_.setDynamicModel(DYN_MODEL_PEDESTRIAN);
    gnss_.setAutoPVT(true);
    return true;
  }

  bool present() const { return present_; }

  bool read(GpsFix& f) {
    if (!present_ || !gnss_.getPVT()) return false;  // non-blocking with autoPVT
    f.fixType = gnss_.getFixType();
    f.siv = gnss_.getSIV();
    f.ok = gnss_.getGnssFixOk() && (f.fixType == 2 || f.fixType == 3 || f.fixType == 4);
    f.lat_e7 = gnss_.getLatitude();
    f.lon_e7 = gnss_.getLongitude();
    int32_t acc = gnss_.getHorizontalAccEst();
    f.hacc_mm = acc < 0 ? 0 : (uint32_t)acc;
    f.unix = (gnss_.getDateValid() && gnss_.getTimeValid()) ? gnss_.getUnixEpoch() : 0;
    return true;
  }

  void standby() {}  // power::sleep() cuts the Qwiic rail

 private:
  Gnss gnss_;
  bool present_ = false;
};
