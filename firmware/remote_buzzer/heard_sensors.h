// What was heard on the air: every sensor's last report, whether reports were missed, and which
// sensors went silent. For any
// unit that listens to the sensors without being their receiver, such as a buzzer or a display.
// It uses no Arduino code, so it can also be tested on a computer.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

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
  uint16_t product = 0;       // kept through a restart, as is the next one
  uint32_t periodS = 0;       // the time between its regular reports. 0: it has not told that yet
  uint32_t aliveAt = 0;       // millis() of its last report or the receiver's last answer to it
  bool onLorawan = false;     // the receiver sent it to a LoRaWAN gateway, so it can't be heard here
  bool silent = false;        // see HeardSensors::judge()
  bool usesHome = false;      // it has the key of the home. Then the published one counts no more
};

// The sensors that are remembered through a restart, as they are kept in a file
struct KnownSensors {
  static constexpr uint8_t kVersion = 2;
  static constexpr size_t kMost = 64;
  struct One {
    uint16_t id, product;
    uint32_t periodS;
    uint8_t usesHome;
  };
  uint8_t version;
  uint8_t count;
  One all[kMost];

  bool believable() const { return version == kVersion && count <= kMost; }
};

class HeardSensors {
 public:
  static constexpr size_t kPlaces = KnownSensors::kMost;  // as many as the receiver has

  // Takes a genuine report. Returns the sensor if the report is new, or nullptr if it is a
  // repetition or an old message that somebody plays again. withHome: it came with the key of the
  // home. After that, a report with the published key may be anybody's.
  HeardSensor* report(const sensorlink::Report& r, float snrDb, float rssiDbm, uint32_t now, bool withHome = false) {
    if (!believes(r.nodeId, withHome)) return nullptr;
    HeardSensor* s = place(r.nodeId, now);
    learnKey(*s, withHome);
    const uint32_t last = s->latest.sequence;
    if (s->hasReport && r.sequence == last) return nullptr;
    if (s->hasReport && r.sequence < last) {
      // A sensor that was erased counts from the beginning again. Three such reports in a row that
      // count up are believed, so that the buzzer does not stay silent for that sensor.
      s->oldInARow = r.sequence > s->lastOld ? s->oldInARow + 1 : r.sequence == s->lastOld ? s->oldInARow : 1;
      s->lastOld = r.sequence;
      if (s->oldInARow < 3) return nullptr;
    }
    learnPeriod(*s, r, now);
    if (s->product != r.product) changed_ = true;
    s->product = r.product;
    s->onLorawan = s->silent = false;
    s->aliveAt = now;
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
  HeardSensor* answer(const sensorlink::Answer& a, uint32_t now, bool withHome = false) {
    if (!believes(a.nodeId, withHome)) return nullptr;
    HeardSensor* s = place(a.nodeId, now);
    learnKey(*s, withHome);
    s->aliveAt = now;  // the receiver heard it just now
    s->silent = false;
    if (a.command == sensorlink::kUseLorawan) s->onLorawan = true;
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

  // ---------- Sensors that went silent ----------

  // Call it every second or so. It marks the sensors that have missed three regular reports. The
  // receiver goes by the same rule.
  void judge(uint32_t now) {
    for (HeardSensor& s : all_) {
      if (!s.id || s.silent || s.onLorawan || !s.product) continue;
      // These two only speak when somebody uses them.
      if (s.product == sensorlink::kRangeProduct || s.product == sensorlink::kPulseProduct) continue;
      uint32_t period = s.periodS ? s.periodS : unknownPeriodS(s.product);
      // To save its battery a sensor reports hourly. After a restart of this unit nobody knows that.
      const bool maySave = !s.hasReport || (s.latest.flags & sensorlink::kBatteryLow);
      if (maySave && period < 3600) period = 3600;
      s.silent = (now - s.aliveAt) / 1000 > period * 3 + 60;
    }
  }

  // After a time in which this unit could not listen: nobody was silent, as far as it knows.
  void startAgain(uint32_t now) {
    for (HeardSensor& s : all_) s.aliveAt = now, s.silent = false;
  }

  // For a sensor that is not used any more.
  bool forget(uint16_t id) {
    for (HeardSensor& s : all_) {
      if (!id || s.id != id) continue;
      s = HeardSensor();
      return changed_ = true;
    }
    return false;
  }

  // When this unit was given another key: what it knew of the sensors' keys says nothing any more.
  void forgetKeys() {
    for (HeardSensor& s : all_) s.usesHome = false;
    changed_ = true;
  }

  // Whether people count on it to call for help or to tell of danger. The receiver has the same list.
  static bool looksAfterPeople(uint16_t product) {
    switch (product) {
      case sensorlink::kGasLeakProduct:
      case sensorlink::kSmokeProduct:
      case sensorlink::kCoProduct:
      case sensorlink::kFallProduct:
      case sensorlink::kCallProduct:
      case sensorlink::kLeakProduct:
      case sensorlink::kFloodProduct: return true;
      default: return false;
    }
  }

  // True once after a sensor came, went or told a new period: then keep() has something new to save.
  bool changed() {
    const bool was = changed_;
    changed_ = false;
    return was;
  }
  void keep(KnownSensors& out) const {
    memset(static_cast<void*>(&out), 0, sizeof(out));
    out.version = KnownSensors::kVersion;
    for (const HeardSensor& s : all_) {
      if (!s.id || !s.product) continue;
      out.all[out.count].id = s.id;
      out.all[out.count].product = s.product;
      out.all[out.count].usesHome = s.usesHome;
      out.all[out.count++].periodS = s.periodS;
    }
  }
  void remember(const KnownSensors& known, uint32_t now) {
    for (size_t i = 0; i < known.count && i < kPlaces; i++) {
      all_[i] = HeardSensor();
      all_[i].id = known.all[i].id;
      all_[i].product = known.all[i].product;
      all_[i].periodS = known.all[i].periodS;
      all_[i].usesHome = known.all[i].usesHome;
      all_[i].heardAt = all_[i].aliveAt = now;
    }
  }

 private:
  bool believes(uint16_t id, bool withHome) const {
    const HeardSensor* s = find(id);
    return withHome || !s || !s->usesHome;
  }
  void learnKey(HeardSensor& s, bool withHome) {
    if (withHome && !s.usesHome) s.usesHome = changed_ = true;
  }

  // Until a sensor has told its period: the first setting of these products, or else the longest
  // first setting that any product has.
  static uint32_t unknownPeriodS(uint16_t product) {
    if (product == sensorlink::kLeakProduct) return 10800;
    return looksAfterPeople(product) ? 3600 : 43200;
  }

  // A sensor tells its settings after a restart and after a change. One that was taken for silent
  // by mistake, because its period was not known, shows it by coming back with the very next number.
  void learnPeriod(HeardSensor& s, const sensorlink::Report& r, uint32_t now) {
    uint32_t period = s.periodS;
    const int32_t told = r.settings.get(sensorlink::kPeriodS, 0);
    if (told > 0 && sensorlink::settingInRange(sensorlink::kPeriodS, told)) period = told;
    else if (!period && s.silent && s.hasReport && r.sequence == s.latest.sequence + 1) period = (now - s.heardAt) / 1000;
    if (period == s.periodS) return;
    s.periodS = period;
    changed_ = true;
  }

  // The sensor's place, or a free one, or that of the sensor that was silent for longest.
  HeardSensor* place(uint16_t id, uint32_t now) {
    HeardSensor* best = &all_[0];
    for (HeardSensor& s : all_) {
      if (s.id == id) return &s;
      if (best->id && (!s.id || now - s.heardAt > now - best->heardAt)) best = &s;
    }
    if (best->id) changed_ = true;
    *best = HeardSensor();
    best->id = id;
    best->heardAt = best->aliveAt = now;
    return best;
  }

  HeardSensor all_[kPlaces];
  bool changed_ = false;
};
