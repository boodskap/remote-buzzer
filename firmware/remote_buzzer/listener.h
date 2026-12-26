// Listens to what sensors tell the home receiver, and to what the receiver answers. It never sends
// anything, so neither of them notices it. For any unit with an SX1262 radio and RadioLib.
#pragma once
#include <Arduino.h>
#include <RadioLib.h>

#include "config.h"
#include "sensor_link.h"

class Listener {
 public:
  struct Message {
    bool isReport = false;  // otherwise it is an answer
    bool withHome = false;  // it came with the key of the home, and not with the published one
    sensorlink::Report report;
    sensorlink::Answer answer;
    float snrDb = 0, rssiDbm = 0;
  };

  Listener(SX1262& radio, uint8_t irqPin) : radio_(radio), irqPin_(irqPin) {}

  // Call this first, and again whenever the radio did something else. The radio must already have
  // been set up with the settings in config.h.
  bool start() {
    radio_.setRxBoostedGainMode(true);  // hears a little better for a little more current
    return radio_.startReceive() == RADIOLIB_ERR_NONE;
  }

  // Call this often, at least every 50 ms. Returns true with a genuine message, if one has come.
  // home: the key of the home, or LINK_KEY if this unit has not been given it.
  bool next(Message& out, const uint8_t* home) {
    if (digitalRead(irqPin_) == LOW) return false;  // stays HIGH from a packet until it is read
    uint8_t data[sensorlink::kMaxReportSize];
    static_assert(sensorlink::kMaxAnswerSize <= sensorlink::kMaxReportSize, "an answer must fit too");
    const size_t size = radio_.getPacketLength();
    const bool good = size > 0 && size <= sizeof(data) && radio_.readData(data, size) == RADIOLIB_ERR_NONE;
    out.snrDb = radio_.getSNR();
    out.rssiDbm = radio_.getRSSI();
    radio_.startReceive();
    if (!good) return false;
    out.withHome = memcmp(home, LINK_KEY, sizeof(LINK_KEY)) != 0;
    if (out.withHome && read(data, size, home, out)) return true;
    out.withHome = false;
    return read(data, size, LINK_KEY, out);
  }

 private:
  static bool read(const uint8_t* data, size_t size, const uint8_t* key, Message& out) {
    out.isReport = sensorlink::decode(data, size, key, out.report);
    return out.isReport || sensorlink::decode(data, size, key, out.answer);
  }

  SX1262& radio_;
  uint8_t irqPin_;
};
