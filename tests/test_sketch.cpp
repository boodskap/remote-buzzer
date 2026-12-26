// Runs the sketch itself: packets in, sound and light out.
#include "check.h"
#include "sensor_node.h"

uint32_t fakeMs = 1000;
int fakePins[32];
FakeScheduler Scheduler;
FakePwm HwPWM2;
FakePower fakePower = {1};
FakeWatchdog fakeWatchdog;
FakeSerial Serial;
Settings settings;
SX1262 radio;
LoRaWANNode lorawan;
bool radioReady = false, justRestarted = true, describeNext = true, reportSoon = false;
uint16_t failuresInARow = 0, silentUplinks = 0;
uint16_t fakeBatteryMv = 4100;
bool fakeAnswers = true;
int fakeRestarts = 0, fakeTimesTold = 0;
sensorlink::Report fakeTold;
std::string fakeFile, fakeKnown;
uint8_t fakeKey[16];
bool fakeHasKey = false;

#include "remote_buzzer.ino"

uint32_t soundMs = 0;     // how long the speaker played since the last look
uint32_t loudest = 0;     // in percent of the pulse
void run(uint32_t ms) {
  soundMs = loudest = 0;
  for (const uint32_t start = fakeMs; fakeMs - start < ms;) {
    frontTask();  // takes 20 ms
    if (HwPWM2.on) {
      soundMs += 25;  // 20 in frontTask and 5 in loop
      const uint32_t width = HwPWM2.on * 100 / HwPWM2.top;
      if (width > loudest) loudest = width;
    }
    loop();
  }
}
void arrive(const uint8_t* data, size_t size) {
  memcpy(radio.data, data, size);
  radio.size = size;
  fakePins[D1] = HIGH;
}
void send(uint16_t id, uint32_t sequence, uint8_t code, int32_t value, const uint8_t* key = LINK_KEY) {
  sensorlink::Report r;
  r.nodeId = id;
  r.sequence = sequence;
  r.product = sensorlink::kLeakProduct;
  r.values.add(code, value);
  uint8_t out[sensorlink::kMaxReportSize];
  arrive(out, sensorlink::encode(r, key, out));
}
void answerTo(uint16_t id, uint32_t sequence, const uint8_t* key = LINK_KEY) {
  sensorlink::Answer a;
  a.nodeId = id;
  a.sequence = sequence;
  uint8_t out[sensorlink::kMaxAnswerSize];
  arrive(out, sensorlink::encode(a, key, out));
}
void press(uint32_t ms) {
  fakePins[D0] = LOW;
  run(ms);
  fakePins[D0] = HIGH;
  run(100);
}
std::string type(const char* text) {
  Serial.out.clear();
  Serial.in += text;
  Serial.in += '\n';
  run(100);
  return Serial.out;
}

int main() {
  fakePins[D0] = HIGH;
  fakePins[PIN_CHARGE_STATUS] = HIGH;
  setup();
  CHECK(radio.listening);
  run(5000);
  CHECK(fakeTimesTold == 1 && fakeTold.product == sensorlink::kBuzzerProduct && fakeTold.values.get(sensorlink::kMainsOn, 0) == 1);
  CHECK(radio.listening && soundMs == 0);

  // A leak: siren at full volume. Neither damaged nor foreign packets do anything.
  const uint8_t otherKey[16] = {1, 2, 3};
  send(0x4A2F, 5, sensorlink::kLeak, 1, otherKey);
  run(1000);
  CHECK(soundMs == 0 && radio.listening);
  radio.damaged = true;
  send(0x4A2F, 5, sensorlink::kLeak, 1);
  run(1000);
  CHECK(soundMs == 0);
  radio.damaged = false;
  send(0x4A2F, 5, sensorlink::kLeak, 1);
  run(2000);
  CHECK(soundMs > 1800 && loudest >= 49);
  press(100);
  run(5000);
  CHECK(soundMs == 0 && fakeTimesTold == 1);  // quiet, and no test
  // Holding the button does not put a siren away
  press(6000);
  CHECK(choices.count == 0);
  send(0x4A2F, 6, sensorlink::kLeak, 0);
  run(2000);
  CHECK(!ringer.any());

  // With nothing to silence, the button tests the speaker and the radio
  press(100);
  CHECK(fakeTimesTold == 2);
  run(500);
  CHECK(soundMs > 200);

  // A chime that somebody does not want again
  send(0x1234, 1, sensorlink::kArrived, 1);
  run(1000);
  CHECK(soundMs > 400 && soundMs < 700 && loudest < 40);
  press(5500);
  CHECK(choices.count == 1);
  run(2000);
  send(0x1234, 2, sensorlink::kArrived, 0);
  run(100);
  send(0x1234, 3, sensorlink::kArrived, 1);
  run(1000);
  CHECK(soundMs == 0);

  // Quiet nights: no ring, but the siren
  settings.product.change(sensorlink::kBuzzer, 0);
  send(0x1235, 1, sensorlink::kCalled, 1);
  run(2000);
  CHECK(soundMs == 0);
  send(0x4A2F, 7, sensorlink::kGasLeak, 1);
  run(1000);
  CHECK(soundMs > 800);
  press(100);
  send(0x4A2F, 8, sensorlink::kGasLeak, 0);
  run(100);
  send(0x1235, 2, sensorlink::kCalled, 0);
  run(100);
  settings.product.change(sensorlink::kBuzzer, 1);

  // Reports that only the receiver hears: two low beeps after the third
  for (int i = 0; i < 3; i++) {
    run(1000);
    CHECK(soundMs == 0);
    answerTo(0x4A2F, 20 + i);
  }
  run(1000);
  CHECK(soundMs >= 260 && soundMs <= 340);

  // Switched on from the receiver: rings on, and the button switches the setting off again
  settings.product.change(sensorlink::kSwitchOn, 1);
  run(400000);
  CHECK(soundMs > 50000);
  press(100);
  CHECK(!setting(sensorlink::kSwitchOn) && fakeTold.values.get(sensorlink::kSwitchedOn, 1) == 0);
  run(20000);
  CHECK(soundMs == 0);

  // Choices over USB
  Serial.open = true;
  CHECK(type("heard").find("4A2F") != std::string::npos);
  CHECK(type("sound 4A2F open chime").find("OK") != std::string::npos);
  CHECK(type("sound 4A2F temperature chime").find("Not understood") != std::string::npos);
  CHECK(type("sound 4A2F open loud").find("Not understood") != std::string::npos);
  CHECK(type("sound").find("Not understood") != std::string::npos);
  CHECK(type("sounds").find("sound 4A2F open chime") != std::string::npos);
  CHECK(type("volume 11").find("Not understood") != std::string::npos);
  CHECK(type("volume 3").find("OK") != std::string::npos && choices.volume == 3);
  CHECK(type("play siren").find("OK") != std::string::npos);
  run(4000);
  send(0x4A2F, 30, sensorlink::kOpen, 1);
  run(1000);
  CHECK(soundMs > 400 && loudest < 6);
  Serial.open = false;
  run(100);
  CHECK(fakeRestarts == 0);
  Choices again;
  CHECK(readFile("", &again, sizeof(again)) && again.believable() && again.count == 2 && again.volume == 3);

  // The receiver goes away: it tries again sooner, and goes on listening
  fakeAnswers = false;
  const int before = fakeTimesTold;
  run(1200000);
  CHECK(fakeTimesTold - before >= 4 && fakeTimesTold - before <= 7 && radio.listening);
  fakeAnswers = true;

  // A power cut until the battery is empty, and power again
  fakePower.USBREGSTATUS = 0;
  fakeBatteryMv = 3500;
  run(700000);
  CHECK(soundMs > 0 && radio.listening);
  fakeBatteryMv = 3200;
  run(130000);
  CHECK(!radio.listening && stopped && (fakeTold.flags & sensorlink::kBatteryLow));
  run(130000);
  CHECK(soundMs == 0);
  fakePower.USBREGSTATUS = 1;
  run(70000);
  CHECK(radio.listening && !stopped);
  fakeBatteryMv = 4100;

  // A leak sensor that reports every minute falls silent: three notes, but no siren
  const auto alive = [](uint32_t sequence) {
    sensorlink::Report r;
    r.nodeId = 0x7777;
    r.sequence = sequence;
    r.product = sensorlink::kLeakProduct;
    r.values.add(sensorlink::kLeak, 0);
    r.settings.add(sensorlink::kPeriodS, 60);
    uint8_t out[sensorlink::kMaxReportSize];
    arrive(out, sensorlink::encode(r, LINK_KEY, out));
  };
  while (ringer.size()) ringer.remove(ringer[0].id, ringer[0].code);
  alive(1);
  run(235000);
  CHECK(soundMs == 0 && !heard.find(0x7777)->silent);
  run(10000);
  CHECK(heard.find(0x7777)->silent && soundMs > 400 && soundMs < 700);
  press(100);
  run(30000);
  CHECK(soundMs == 0 && ringer.any());
  alive(2);  // back again: the light goes out
  run(1500);
  CHECK(!ringer.any() && !heard.find(0x7777)->silent);
  // "Never again" with the button, and the way back over USB
  run(245000);
  CHECK(heard.find(0x7777)->silent);
  press(5500);
  CHECK(!ringer.any() && choices.soundForSilence(0x7777, true) == kNoSound);
  run(1000);  // the three falling beeps
  run(20000);
  CHECK(soundMs == 0);
  Serial.open = true;
  CHECK(type("heard").find("7777  SILENT: none") != std::string::npos);
  CHECK(type("sounds").find("sound 7777 silent none") != std::string::npos);
  CHECK(type("sound 7777 silent usual").find("OK") != std::string::npos);
  run(2000);
  CHECK(soundMs > 400);
  // A sensor that was given away. It is no longer in the file either.
  CHECK(fakeKnown.size() == sizeof(KnownSensors));
  const std::string before7777 = fakeKnown;
  CHECK(type("forget 7777").find("OK") != std::string::npos && !heard.find(0x7777) && !ringer.any());
  CHECK(type("forget 7777").find("Not understood") != std::string::npos);
  run(65000);
  CHECK(fakeKnown != before7777);
  Serial.open = false;
  run(100);
  // While the battery was empty nobody listened, so nobody is called silent afterwards
  alive(3);
  run(1000);
  fakePower.USBREGSTATUS = 0;
  fakeBatteryMv = 3200;
  run(130000);
  CHECK(stopped);
  run(400000);
  fakePower.USBREGSTATUS = 1;
  fakeBatteryMv = 4100;
  run(70000);
  CHECK(!stopped && !heard.find(0x7777)->silent && !ringer.any());
  run(250000);
  CHECK(heard.find(0x7777)->silent);
  // The file brings the sensors back after a restart
  loadKnownSensors();
  CHECK(heard.find(0x7777) && !heard.find(0x7777)->silent && heard.find(0x7777)->periodS == 60);

  // The key of the home. Until the buzzer has it, a sensor that speaks with it can't be heard.
  while (ringer.size()) ringer.remove(ringer[0].id, ringer[0].code);
  const uint8_t home[16] = {0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF, 0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF};
  send(0x5151, 1, sensorlink::kLeak, 1, home);
  run(1000);
  CHECK(!heard.find(0x5151) && soundMs == 0);
  const int restartsBefore = fakeRestarts;
  Serial.open = true;
  CHECK(type("key 123").find("Not understood") != std::string::npos);
  CHECK(type("key 0123456789ABCDEF0123456789ABCDEF").find("OK") != std::string::npos);
  Serial.open = false;
  run(100);
  CHECK(fakeRestarts == restartsBefore + 1);  // so that the receiver hears the buzzer soon with its new key
  // A sensor that still has the published key is heard as before, and then with the home's
  send(0x5151, 2, sensorlink::kLeak, 0);
  run(1000);
  CHECK(heard.find(0x5151) && !heard.find(0x5151)->usesHome);
  send(0x5151, 3, sensorlink::kLeak, 1, home);
  run(1000);
  CHECK(heard.find(0x5151)->usesHome && soundMs > 800);
  send(0x5151, 4, sensorlink::kLeak, 0, home);
  run(1000);
  CHECK(!ringer.any());
  // From then on the published key counts no more for it, neither for a report nor for an answer
  send(0x5151, 5, sensorlink::kLeak, 1);
  run(1000);
  CHECK(!ringer.any() && soundMs == 0 && heard.find(0x5151)->latest.sequence == 4);
  answerTo(0x5151, 9);
  run(100);
  CHECK(heard.find(0x5151)->missed == 0);
  answerTo(0x5151, 9, home);
  run(100);
  CHECK(heard.find(0x5151)->missed == 1);
  // Also after a restart
  run(61000);
  loadKnownSensors();
  CHECK(heard.find(0x5151)->usesHome);
  send(0x5151, 10, sensorlink::kLeak, 1);
  run(1000);
  CHECK(!ringer.any());
  // Without the key again, the buzzer starts afresh
  Serial.open = true;
  CHECK(type("key none").find("OK") != std::string::npos && !heard.find(0x5151)->usesHome);
  Serial.open = false;
  run(100);

  // LoRaWAN: joins as Class C, and a downlink rings within a second
  settings.link = kLorawan;
  run(1300000);
  CHECK(lorawan.in && lorawan.cls == RADIOLIB_LORAWAN_CLASS_C);
  sensorlink::Writer w(lorawan.down, sizeof(lorawan.down));
  w.u8(sensorlink::kNoCommand);
  w.item({sensorlink::kSwitchOn, 1});
  lorawan.size = w.size();
  run(1000);
  CHECK(soundMs > 500);
  run(3000);
  CHECK(fakeTold.values.get(sensorlink::kSwitchedOn, 0) == 1);
  puts("sketch: good");
}
