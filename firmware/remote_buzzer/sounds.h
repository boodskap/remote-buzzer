// Which reading makes which sound, and what to play at every moment.
// It uses no Arduino code, so it can also be tested on a computer.
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "sensor_link.h"

enum Sound : uint8_t { kNoSound = 0, kChime = 1, kRing = 2, kSiren = 3 };
static const char* const SOUND_NAMES[] = {"none", "chime", "ring", "siren"};

// Not a reading: it stands for a sensor that went silent, in the choices and in the Ringer.
constexpr uint8_t kSilentCode = 255;
constexpr const char* SILENT_NAME = "silent";

// The sound for a reading that says yes, until somebody chooses another one.
inline Sound usualSound(uint8_t code) {
  switch (code) {
    case sensorlink::kLeak:
    case sensorlink::kGasLeak:
    case sensorlink::kSmoke:
    case sensorlink::kCoAlarm:
    case sensorlink::kFallen:
    case sensorlink::kWaterHigh:
      return kSiren;
    case sensorlink::kCalled:
    case sensorlink::kAlarm:
    case sensorlink::kRunningDry:
    case sensorlink::kLeftOn:
    case sensorlink::kLeftOpen:
    case sensorlink::kMissed:
    case sensorlink::kDisturbed:
      return kRing;
  }
  const sensorlink::ValueKind* k = sensorlink::valueKind(code);
  return k && k->alarm ? kChime : kNoSound;
}

// ---------- What people chose ----------

struct Rule {
  uint16_t id;    // 0: every sensor
  uint8_t code;   // a yes-or-no reading, or kSilentCode. 0: every reading that the receiver warns about
  uint8_t sound;
};

struct Choices {
  static constexpr uint8_t kVersion = 1;
  static constexpr size_t kMost = 40;
  uint8_t version;
  uint8_t volume;  // 1 to 10
  uint8_t count;
  Rule rules[kMost];

  void clear(uint8_t firstVolume) {
    memset(static_cast<void*>(this), 0, sizeof(*this));
    version = kVersion;
    volume = firstVolume;
  }
  bool believable() const {
    if (version != kVersion || volume < 1 || volume > 10 || count > kMost) return false;
    for (size_t i = 0; i < count; i++) if (rules[i].sound > kSiren) return false;
    return true;
  }
  const Rule* find(uint16_t id, uint8_t code) const {
    for (size_t i = 0; i < count; i++) if (rules[i].id == id && rules[i].code == code) return &rules[i];
    return nullptr;
  }
  void forget(uint16_t id, uint8_t code) {
    for (size_t i = 0; i < count; i++) {
      if (rules[i].id != id || rules[i].code != code) continue;
      rules[i] = rules[--count];
      return;
    }
  }
  bool choose(uint16_t id, uint8_t code, Sound sound) {
    forget(id, code);
    if (count >= kMost) return false;
    rules[count].id = id;
    rules[count].code = code;
    rules[count++].sound = sound;
    return true;
  }
  // The closest choice counts: this reading of this sensor, all of this sensor, this reading of
  // every sensor, everything.
  Sound soundFor(uint16_t id, uint8_t code) const {
    const sensorlink::ValueKind* k = sensorlink::valueKind(code);
    if (!k || !k->yesNo) return kNoSound;
    const Rule* rule = find(id, code);
    if (!rule && k->alarm) rule = find(id, 0);
    if (!rule) rule = find(0, code);
    if (!rule && k->alarm) rule = find(0, 0);
    return rule ? static_cast<Sound>(rule->sound) : usualSound(code);
  }
  // For a sensor that went silent. A choice for "all" readings counts only if it is for no sound:
  // whoever wants to hear every reading of a door has not asked for this.
  Sound soundForSilence(uint16_t id, bool looksAfterPeople) const {
    const Rule* rule = find(id, kSilentCode);
    if (!rule && noneFor(id)) return kNoSound;
    if (!rule) rule = find(0, kSilentCode);
    if (!rule && noneFor(0)) return kNoSound;
    return rule ? static_cast<Sound>(rule->sound) : looksAfterPeople ? kRing : kNoSound;
  }

 private:
  bool noneFor(uint16_t id) const {
    const Rule* rule = find(id, 0);
    return rule && rule->sound == kNoSound;
  }
};

// ---------- Tones ----------

constexpr uint32_t CHIME_MS = 550;
constexpr uint32_t RING_EVERY_MS = 15000;
constexpr uint32_t RING_FOR_MS = 5 * 60000UL;
constexpr uint32_t SIREN_STEADY_MS = 5 * 60000UL;     // after this, 10 seconds in every minute
constexpr uint32_t SIREN_REMIND_MS = 10 * 60000UL;    // after the button was pressed, while it still says yes
constexpr uint32_t SIREN_REMIND_FOR_MS = 5000;

inline uint16_t toneOf(Sound sound, uint32_t t) {
  switch (sound) {
    case kSiren:
      return t / 300 % 2 ? 1900 : 2400;
    case kRing: {  // ding-dong, twice
      t %= RING_EVERY_MS;
      if (t >= 1400) t -= 1400;
      else if (t >= 1200) return 0;
      return t < 500 ? 880 : t < 1200 ? 660 : 0;
    }
    case kChime:
      return t < 150 ? 1000 : t < 300 ? 1300 : t < CHIME_MS ? 1600 : 0;
    default:
      return 0;
  }
}

// Three falling notes for a sensor that went silent, so that nobody takes it for a call. With "ring"
// they come every 15 seconds for five minutes, and then once an hour until the button is pressed.
constexpr uint32_t SILENT_REMIND_MS = 3600000;
inline uint16_t toneOfSilence(Sound sound, uint32_t t) {
  if (sound == kSiren) return toneOf(kSiren, t);
  if (sound == kRing) t %= RING_EVERY_MS;
  return t < 180 ? 740 : t < 360 ? 590 : t < 540 ? 440 : 0;
}

// ---------- What is going on ----------

class Ringer {
 public:
  static constexpr size_t kMost = 32;
  struct Trouble {
    uint16_t id;
    uint8_t code;      // 0: somebody switched the buzzer on by radio. kSilentCode: the sensor went silent
    Sound sound;
    bool hushed;
    int32_t count;     // of a call button: another press rings again
    uint32_t since, hushedAt;
  };

  // Takes a new report. Returns true if something new began to sound.
  bool heard(const sensorlink::Report& r, const Choices& choices, uint32_t now) {
    bool began = false;
    const int32_t count = r.values.get(sensorlink::kCount, 0);
    for (size_t i = 0; i < r.values.count; i++) {
      const uint8_t code = r.values.list[i].code;
      if (r.values.find(code) != &r.values.list[i]) continue;  // the second one of a kind was looked at with the first
      bool yes = false;
      for (size_t j = i; j < r.values.count; j++) yes |= r.values.list[j].code == code && r.values.list[j].value != 0;
      const Sound sound = yes ? choices.soundFor(r.nodeId, code) : kNoSound;
      if (sound == kNoSound) {
        remove(r.nodeId, code);
        continue;
      }
      Trouble* t = find(r.nodeId, code);
      const bool calledAgain = t && code == sensorlink::kCalled && t->count != count;
      if (t && !calledAgain && t->sound == sound) continue;
      if (!t) t = add();
      if (!t) continue;
      *t = {r.nodeId, code, sound, false, count, now, 0};
      last_ = *t;
      hasLast_ = true;
      began = true;
    }
    return began;
  }

  // A sensor went silent, or is heard again. It may be told as often as you like. Returns true if
  // it began to sound.
  bool silent(uint16_t id, Sound sound, uint32_t now) {
    if (sound == kNoSound) return remove(id, kSilentCode), false;
    Trouble* t = find(id, kSilentCode);
    if (t && t->sound == sound) return false;
    if (!t && count_ >= kMost) return false;  // there is enough noise already
    if (!t) t = add();
    *t = {id, kSilentCode, sound, false, 0, now, 0};
    last_ = *t;
    hasLast_ = true;
    return true;
  }

  // Rings until it is switched off, or until hush().
  void switchOn(bool on, uint32_t now) {
    if (!on) return remove(0, 0);
    if (find(0, 0)) return;
    if (Trouble* t = add()) *t = {0, 0, kRing, false, 0, now, 0};
  }

  // The button: quiet for now. Returns false if there was nothing to quieten.
  bool hush(uint32_t now) {
    bool any = false;
    for (size_t i = 0; i < count_; i++) {
      Trouble& t = all_[i];
      const bool reminds = t.code == kSilentCode && t.sound == kRing && !t.hushed;  // also between two of them
      if (!current(t, now) && !reminds) continue;
      t.hushed = true;
      t.hushedAt = now;
      any = true;
    }
    return any;
  }

  // The tone to play now, or 0. onlySiren: the setting that keeps the nights quiet.
  uint16_t tone(uint32_t now, bool onlySiren, Sound& playing) const {
    const Trouble* best = nullptr;
    for (size_t i = 0; i < count_; i++) {
      const Trouble& t = all_[i];
      if (onlySiren && t.sound != kSiren && t.code != 0) continue;
      if (audible(t, now) && (!best || t.sound > best->sound)) best = &t;
    }
    playing = best ? best->sound : kNoSound;
    if (!best) return 0;
    const uint32_t age = now - best->since;
    return best->code == kSilentCode ? toneOfSilence(best->sound, age) : toneOf(best->sound, age);
  }

  // Whether some sensor still says yes, sounding or not.
  bool any() const { return count_ > 0; }
  size_t size() const { return count_; }
  const Trouble& operator[](size_t i) const { return all_[i]; }

  // The last thing that began to sound, for "not this one again". Only within ten minutes.
  bool lastBegan(uint32_t now, Trouble& out) const {
    out = last_;
    return hasLast_ && now - last_.since < 10 * 60000UL;
  }

  void remove(uint16_t id, uint8_t code) {
    Trouble* t = find(id, code);
    if (t) *t = all_[--count_];
  }
  void removeAll(uint16_t id) {
    for (size_t i = count_; i-- > 0;) if (all_[i].id == id) all_[i] = all_[--count_];
  }

 private:
  // Whether it would sound without the button
  static bool current(const Trouble& t, uint32_t now) {
    if (t.hushed) return t.sound == kSiren && now - t.hushedAt >= SIREN_REMIND_MS;
    if (t.sound == kSiren || t.code == 0) return true;
    const uint32_t age = now - t.since;
    if (t.code == kSilentCode && t.sound == kRing && age % SILENT_REMIND_MS < CHIME_MS) return true;
    return age < (t.sound == kRing ? RING_FOR_MS : CHIME_MS);
  }
  static bool audible(const Trouble& t, uint32_t now) {
    if (!current(t, now)) return false;
    if (t.sound != kSiren) return true;
    if (t.hushed) return (now - t.hushedAt) % SIREN_REMIND_MS < SIREN_REMIND_FOR_MS;
    const uint32_t age = now - t.since;
    return age < SIREN_STEADY_MS || age % 60000 < 10000;
  }
  Trouble* find(uint16_t id, uint8_t code) {
    for (size_t i = 0; i < count_; i++) if (all_[i].id == id && all_[i].code == code) return &all_[i];
    return nullptr;
  }
  // A new place. If all are taken, a siren takes the place of something less urgent.
  Trouble* add() {
    if (count_ < kMost) return &all_[count_++];
    for (Trouble& t : all_) if (t.sound != kSiren) return &t;
    return nullptr;
  }

  Trouble all_[kMost] = {};
  size_t count_ = 0;
  Trouble last_ = {};
  bool hasLast_ = false;
};
