// Which reading makes which sound, for how long, and what was heard or missed on the air.
#include "check.h"
#include "heard_sensors.h"
#include "sounds.h"

using namespace sensorlink;

Report from(uint16_t id, uint32_t sequence, uint8_t code, int32_t value) {
  Report r;
  r.nodeId = id;
  r.sequence = sequence;
  r.values.add(code, value);
  return r;
}
Sound playing(const Ringer& ringer, uint32_t now, bool onlySiren = false) {
  Sound s;
  ringer.tone(now, onlySiren, s);
  return s;
}

void testChoices() {
  static Choices c;
  c.clear(8);
  CHECK(c.believable());
  CHECK(c.soundFor(1, kLeak) == kSiren && c.soundFor(1, kCalled) == kRing && c.soundFor(1, kArrived) == kChime);
  CHECK(c.soundFor(1, kOpen) == kNoSound && c.soundFor(1, kTemperature) == kNoSound && c.soundFor(1, 200) == kNoSound);
  // The closest choice wins
  CHECK(c.choose(0, 0, kNoSound));
  CHECK(c.soundFor(1, kLeak) == kNoSound);
  CHECK(c.choose(0, kLeak, kRing) && c.soundFor(1, kLeak) == kRing);
  CHECK(c.choose(1, 0, kChime) && c.soundFor(1, kLeak) == kChime && c.soundFor(2, kLeak) == kRing);
  CHECK(c.choose(1, kLeak, kSiren) && c.soundFor(1, kLeak) == kSiren);
  // "all" readings means those that the receiver warns about, not every door that opens
  CHECK(c.soundFor(1, kOpen) == kNoSound);
  CHECK(c.choose(1, kOpen, kChime) && c.soundFor(1, kOpen) == kChime);
  CHECK(c.count == 5);
  CHECK(c.choose(1, kOpen, kRing) && c.count == 5);
  c.forget(1, kLeak);
  CHECK(c.soundFor(1, kLeak) == kChime);
  while (c.count < Choices::kMost) CHECK(c.choose(100 + c.count, kLeak, kRing));
  CHECK(!c.choose(99, kLeak, kRing));
  c.volume = 0;
  CHECK(!c.believable());
}

void testRinging() {
  static Choices c;
  c.clear(8);
  static Ringer r;
  uint32_t t = 0xFFFFFF00;  // across the turn of the clock
  // A call rings, stops for the button, and rings for another press although it never said no
  Report call = from(7, 1, kCalled, 1);
  call.values.add(kCount, 1);
  CHECK(r.heard(call, c, t) && playing(r, t) == kRing);
  CHECK(!r.heard(call, c, t + 1000));  // the hourly report says it again
  CHECK(r.hush(t + 2000) && playing(r, t + 2000) == kNoSound && !r.hush(t + 2100) && r.any());
  call.values.change(kCount, 2);
  CHECK(r.heard(call, c, t + 3000) && playing(r, t + 3000) == kRing);
  CHECK(playing(r, t + 3000 + RING_FOR_MS) == kNoSound);
  CHECK(!r.heard(from(7, 2, kCalled, 0), c, t + 4000) && !r.any());

  // A siren goes on until the button, and comes back while the leak lasts
  t = 1000000;
  CHECK(r.heard(from(9, 1, kLeak, 1), c, t) && playing(r, t + 1000) == kSiren);
  CHECK(playing(r, t + SIREN_STEADY_MS + 5000) == kSiren && playing(r, t + SIREN_STEADY_MS + 30000) == kNoSound);
  CHECK(r.heard(call, c, t) && playing(r, t) == kSiren);  // the more urgent one
  CHECK(r.hush(t + 20000) && playing(r, t + 21000) == kNoSound);
  CHECK(playing(r, t + 20000 + SIREN_REMIND_MS + 100) == kSiren);
  CHECK(playing(r, t + 20000 + SIREN_REMIND_MS + 6000) == kNoSound);
  // A press during the pause of a siren counts as well
  CHECK(r.hush(t + 20000 + SIREN_REMIND_MS + 6000) && playing(r, t + 20000 + 2 * SIREN_REMIND_MS + 100) == kNoSound);
  r.heard(from(9, 2, kLeak, 0), c, t);
  CHECK(r.heard(from(9, 3, kLeak, 1), c, t) && playing(r, t) == kSiren);
  r.remove(9, kLeak);
  r.remove(7, kCalled);
  CHECK(!r.any());

  // A chime once. Quiet nights: only the siren, and what was switched on by radio
  CHECK(r.heard(from(5, 1, kArrived, 1), c, t) && playing(r, t) == kChime && playing(r, t, true) == kNoSound);
  CHECK(playing(r, t + CHIME_MS) == kNoSound);
  r.switchOn(true, t);
  CHECK(playing(r, t + 24 * 3600000UL, true) == kRing);
  r.switchOn(false, t);
  CHECK(playing(r, t + 1000) == kNoSound);
  // A reading that is left out changes nothing. Two of a kind: one yes is enough
  CHECK(!r.heard(from(5, 2, kTemperature, 1), c, t) && r.any());
  Report two = from(6, 1, kLeak, 0);
  two.values.add(kLeak, 1);
  CHECK(r.heard(two, c, t) && !r.heard(two, c, t));
  // All places taken: a siren still gets one
  for (uint16_t i = 0; i < 40; i++) r.heard(from(1000 + i, 1, kCalled, 1), c, t);
  CHECK(r.size() == Ringer::kMost && r.heard(from(2000, 1, kGasLeak, 1), c, t) && playing(r, t) == kSiren);
}

void testHeard() {
  static HeardSensors h;
  CHECK(h.report(from(1, 65537, kOpen, 0), 5, -90, 0));
  CHECK(!h.report(from(1, 65537, kOpen, 0), 5, -90, 0));  // the sensor repeated it
  CHECK(!h.report(from(1, 65536, kOpen, 1), 5, -90, 0));  // an old one, played again
  CHECK(!h.report(from(1, 65536, kOpen, 1), 5, -90, 0) && !h.report(from(1, 65536, kOpen, 1), 5, -90, 0));
  CHECK(!h.report(from(1, 10, kOpen, 1), 5, -90, 0) && !h.report(from(1, 11, kOpen, 1), 5, -90, 0));
  CHECK(h.report(from(1, 12, kOpen, 1), 5, -90, 0));  // an erased sensor is believed the third time

  Answer a;
  a.nodeId = 1;
  a.sequence = 12;
  CHECK(!h.answer(a, 0));
  a.sequence = 13;
  CHECK(h.answer(a, 0) && !h.answer(a, 0));  // the receiver answered a repetition
  a.sequence = 14;
  CHECK(h.answer(a, 0) && h.find(1)->missedInARow == 2);
  CHECK(h.report(from(1, 15, kOpen, 1), 5, -90, 0) && h.find(1)->missedInARow == 0 && h.find(1)->missed == 2);
  // The place of the sensor that was silent for longest is given away
  for (uint16_t i = 2; i <= 65; i++) CHECK(h.report(from(i, 1, kOpen, 0), 5, -90, i));
  CHECK(!h.find(1) && h.find(2) && h.find(65));
}

void testSilence() {
  // The choices: the closest one, and "all" only when it asks for quiet
  static Choices c;
  c.clear(8);
  CHECK(!valueKind(kSilentCode));  // no reading may get this code
  CHECK(c.soundForSilence(1, true) == kRing && c.soundForSilence(1, false) == kNoSound);
  CHECK(c.choose(1, 0, kSiren) && c.soundForSilence(1, true) == kRing && c.soundForSilence(1, false) == kNoSound);
  CHECK(c.choose(0, 0, kNoSound) && c.soundForSilence(2, true) == kNoSound);
  CHECK(c.choose(0, kSilentCode, kChime) && c.soundForSilence(2, true) == kChime);
  CHECK(c.choose(2, 0, kNoSound) && c.soundForSilence(2, true) == kNoSound && c.soundForSilence(3, true) == kChime);
  CHECK(c.choose(2, kSilentCode, kRing) && c.soundForSilence(2, false) == kRing && c.believable());

  // The sound: five minutes, then once an hour until the button, and gone when the sensor is back
  static Ringer r;
  uint32_t t = 0xFFFFFF00;
  Sound s;
  CHECK(r.silent(4, kRing, t) && !r.silent(4, kRing, t + 1000) && r.size() == 1);
  CHECK(r.tone(t, false, s) == 740 && r.tone(t + 200, false, s) == 590 && r.tone(t + 600, false, s) == 0);
  CHECK(playing(r, t, true) == kNoSound);  // quiet nights
  CHECK(playing(r, t + RING_FOR_MS + 1000) == kNoSound && r.any());
  CHECK(playing(r, t + SILENT_REMIND_MS) == kRing && playing(r, t + SILENT_REMIND_MS + 600) == kNoSound);
  CHECK(r.hush(t + SILENT_REMIND_MS + 900000) && !r.hush(t + SILENT_REMIND_MS + 901000));  // between two of them
  CHECK(playing(r, t + 2 * SILENT_REMIND_MS) == kNoSound && !r.silent(4, kRing, t + 2 * SILENT_REMIND_MS));
  CHECK(!r.silent(4, kNoSound, t) && !r.any());
  CHECK(r.silent(4, kChime, t) && playing(r, t) == kChime && playing(r, t + SILENT_REMIND_MS) == kNoSound);
  c.clear(8);
  CHECK(r.heard(from(4, 1, kLeak, 1), c, t) && r.size() == 2);
  r.removeAll(4);
  CHECK(!r.any());

  // Who is silent. A door that told its period: three of them and a minute
  static HeardSensors h;
  const auto told = [](uint16_t id, uint32_t n, uint16_t product, int32_t periodS) {
    Report x = from(id, n, kTemperature, 1);
    x.product = product;
    if (periodS) x.settings.add(kPeriodS, periodS);
    return x;
  };
  constexpr uint32_t kHour = 3600000;
  t = 0xFFFFFFFF - 1000000;  // across the turn of the clock
  h.report(told(1, 1, kDoorProduct, 600), 5, -90, t);
  h.report(told(1, 2, kDoorProduct, 0), 5, -90, t);  // told once is enough
  h.judge(t + 1860000);
  CHECK(!h.find(1)->silent);
  h.judge(t + 1862000);
  CHECK(h.find(1)->silent);
  h.judge(t);
  CHECK(h.find(1)->silent);  // until it is heard, however long that takes
  h.report(told(1, 3, kDoorProduct, 0), 5, -90, t + 1900000);
  CHECK(!h.find(1)->silent && h.find(1)->periodS == 600);
  // With a low battery it reports hourly
  Report low = told(1, 4, kDoorProduct, 0);
  low.flags = kBatteryLow;
  h.report(low, 5, -90, t);
  h.judge(t + 3 * kHour);
  CHECK(!h.find(1)->silent);
  h.judge(t + 3 * kHour + 62000);
  CHECK(h.find(1)->silent);
  // The receiver's answer shows that it lives, also when this unit did not hear it
  Answer a;
  a.nodeId = 1;
  a.sequence = 5;
  h.answer(a, t + 4 * kHour);
  h.judge(t + 4 * kHour + 1000);
  CHECK(!h.find(1)->silent);
  // Sent to a LoRaWAN gateway: out of reach on purpose, until it comes back
  a.sequence = 6;
  a.command = kUseLorawan;
  h.answer(a, t);
  h.judge(t + 100 * kHour);
  CHECK(!h.find(1)->silent);
  h.report(told(1, 7, kDoorProduct, 0), 5, -90, t);
  h.judge(t + 100 * kHour);
  CHECK(h.find(1)->silent);
  // Unknown periods. The leak sensor reports every three hours, others for people hourly, the rest at least twice a day
  h.report(told(2, 1, kLeakProduct, 0), 5, -90, t);
  h.report(told(3, 1, kSmokeProduct, 0), 5, -90, t);
  h.report(told(4, 1, kTankProduct, 0), 5, -90, t);
  h.report(told(5, 1, kRangeProduct, 60), 5, -90, t);
  h.judge(t + 9 * kHour);
  CHECK(!h.find(2)->silent && h.find(3)->silent && !h.find(4)->silent);
  h.judge(t + 10 * kHour);
  CHECK(h.find(2)->silent && !h.find(4)->silent);
  h.judge(t + 37 * kHour);
  CHECK(h.find(4)->silent && !h.find(5)->silent);
  // It was not silent but slow: the next number after 14 hours. Not learned when one was missed.
  h.report(told(2, 2, kLeakProduct, 0), 5, -90, t + 14 * kHour);
  h.report(told(3, 3, kSmokeProduct, 0), 5, -90, t + 14 * kHour);
  CHECK(h.find(2)->periodS == 14 * 3600 && h.find(3)->periodS == 0);

  // Kept through a restart
  static KnownSensors known;
  CHECK(h.changed() && !h.changed());
  h.report(told(4, 2, kTankProduct, 0), 5, -90, t);
  CHECK(!h.changed());  // nothing to save for an ordinary report
  h.keep(known);
  CHECK(known.believable() && known.count == 5);
  static HeardSensors again;
  again.remember(known, 5000);
  CHECK(again.find(1)->periodS == 600 && again.find(1)->product == kDoorProduct && !again.find(1)->hasReport);
  again.judge(5000 + 3 * kHour);
  CHECK(!again.find(1)->silent);  // it may be saving its battery
  again.judge(5000 + 3 * kHour + 62000);
  CHECK(again.find(1)->silent && !again.find(2)->silent);
  again.startAgain(4 * kHour);
  again.judge(5 * kHour);
  CHECK(!again.find(1)->silent);
  CHECK(again.forget(1) && again.changed() && !again.forget(1) && !again.forget(0));
}

int main() {
  testChoices();
  testRinging();
  testHeard();
  testSilence();
  puts("logic: good");
}
