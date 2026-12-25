// What was heard on the air: every sensor's last report, and whether reports were missed. For any
// unit that listens to the sensors without being their receiver, such as a buzzer or a display.
// It uses no Arduino code, so it can also be tested on a computer.
#pragma once
#include <stddef.h>
#include <stdint.h>

#include "sensor_link.h"

struct HeardSensor {
  uint16_t id = 0;  // 0: this place is free
  sensorlink::Report latest;
  bool hasReport = false;     // false while only the receiver's answers to it were heard
  uint32_t heardAt = 0;       // millis() of the last report, or of the first answer
  float snrDb = 0, rssiDbm = 0;
  uint16_t missed = 0;        // reports that the receiver answered but that were not heard here
  uint8_t missedInARow = 0;
  uint32_t lastMissed = 0;    // sequence number
  uint32_t lastOld = 0;       // for a sensor whose numbers began again, see report()
  uint8_t oldInARow = 0;
};

class HeardSensors {
 public:
  static constexpr size_t kPlaces = 32;  // as many as the receiver has

  // Takes a genuine report. Returns the sensor if the report is new, or nullptr if it is a
  // repetition or an old message that somebody plays again.
  HeardSensor* report(const sensorlink::Report& r, float snrDb, float rssiDbm, uint32_t now) {
    HeardSensor* s = place(r.nodeId, now);
    const uint32_t last = s->latest.sequence;
    if (s->hasReport && r.sequence == last) return nullptr;
    if (s->hasReport && r.sequence < last) {
      // A sensor that was erased counts from the beginning again. Three such reports in a row that
      // count up are believed, so that the buzzer does not stay silent for that sensor.
      s->oldInARow = r.sequence > s->lastOld ? s->oldInARow + 1 : r.sequence == s->lastOld ? s->oldInARow : 1;
      s->lastOld = r.sequence;
      if (s->oldInARow < 3) return nullptr;
    }
    s->latest = r;
    s->hasReport = true;
    s->heardAt = now;
    s->snrDb = snrDb;
    s->rssiDbm = rssiDbm;
    s->missedInARow = 0;
    s->oldInARow = 0;
    s->lastOld = 0;
    return s;
  }

  // Takes the receiver's answer to a sensor. Returns the sensor if the report that it answers was
  // not heard here: then this unit is in a worse place than the receiver.
  HeardSensor* answer(const sensorlink::Answer& a, uint32_t now) {
    HeardSensor* s = place(a.nodeId, now);
    if (s->hasReport && a.sequence <= s->latest.sequence) return nullptr;
    if (s->missed > 0 && a.sequence == s->lastMissed) return nullptr;
    s->lastMissed = a.sequence;
    if (s->missed < UINT16_MAX) s->missed++;
    if (s->missedInARow < UINT8_MAX) s->missedInARow++;
    return s;
  }

  const HeardSensor* find(uint16_t id) const {
    for (const HeardSensor& s : all_) if (s.id == id && id) return &s;
    return nullptr;
  }
  const HeardSensor& operator[](size_t i) const { return all_[i]; }

 private:
  // The sensor's place, or a free one, or that of the sensor that was silent for longest.
  HeardSensor* place(uint16_t id, uint32_t now) {
    HeardSensor* best = &all_[0];
    for (HeardSensor& s : all_) {
      if (s.id == id) return &s;
      if (best->id && (!s.id || now - s.heardAt > now - best->heardAt)) best = &s;
    }
    *best = HeardSensor();
    best->id = id;
    best->heardAt = now;
    return best;
  }

  HeardSensor all_[kPlaces];
};
