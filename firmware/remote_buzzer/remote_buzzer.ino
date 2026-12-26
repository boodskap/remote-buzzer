// Remote buzzer: Seeed XIAO nRF52840 + Wio-SX1262 + an amplifier with a speaker, a button and a light.
//
// It listens to the reports that sensors send to the home receiver, and sounds for the ones that
// people chose. Or it waits for word from a LoRaWAN gateway. It is a convenience and not a certified
// alarm: a report that it does not hear makes no sound.
//
// The speaker, the button and the light have a task of their own, so that they also work while the
// radio is busy. Radio, LoRaWAN and settings are in sensor_node.h, which every sensor product
// shares. This sketch has its own loop in place of runNode(), because a sensor sleeps and this
// listens all the time.
#include "sensor_node.h"

#include "heard_sensors.h"
#include "listener.h"
#include "sounds.h"

constexpr uint8_t PIN_BUTTON = D0;   // to GND
constexpr uint8_t PIN_SPEAKER = D6;  // through 10k and 1k to the amplifier's input
constexpr uint8_t PIN_LIGHT = D7;    // 470 ohm and a green LED to GND
constexpr const char* CHOICES_FILE = "/choices";
constexpr const char* KNOWN_FILE = "/known";

Listener listener(radio, PIN_LORA_IRQ);
HeardSensors heard;
Choices choices;

// ---------- The task for speaker, button and light ----------

// Shared by both tasks: only touch these between taskENTER_CRITICAL and taskEXIT_CRITICAL.
Ringer ringer;
struct Beep {
  uint16_t hz, ms;
};
const Beep* beeps = nullptr;  // short answers to the button, up to one with ms = 0
uint32_t beepsSince = 0;

// Simple values that one task writes and the other one reads
volatile bool pressed = false, heldLong = false, hushedNow = false;
volatile bool radioFault = false, quietNights = false, stopped = false;
volatile uint8_t volume = FIRST_VOLUME;
volatile uint32_t flashUntil = 0;

const Beep BEEPS_YES[] = {{1300, 100}, {0, 60}, {1700, 200}, {0, 0}};
const Beep BEEPS_NO[] = {{500, 500}, {0, 0}};
const Beep BEEPS_NEVER_AGAIN[] = {{1700, 150}, {0, 60}, {1300, 150}, {0, 60}, {900, 250}, {0, 0}};
const Beep BEEPS_WEAK[] = {{700, 150}, {0, 150}, {700, 150}, {0, 0}};
const Beep BEEPS_LOW_BATTERY[] = {{1000, 60}, {0, 100}, {1000, 60}, {0, 0}};

void play(const Beep* what) {
  taskENTER_CRITICAL();
  beeps = what;
  beepsSince = millis();
  taskEXIT_CRITICAL();
}

// Plays a tone, or silence for 0. A narrower pulse is quieter.
void speaker(uint16_t hz, uint8_t loudness) {
  static uint16_t hzNow = 0;
  static uint8_t loudnessNow = 0;
  if (hz == hzNow && loudness == loudnessNow) return;
  if (hzNow) {
    HwPWM2.stop();
    HwPWM2.removePin(PIN_SPEAKER);
    pinMode(PIN_SPEAKER, OUTPUT);
    digitalWrite(PIN_SPEAKER, LOW);
  }
  hzNow = hz;
  loudnessNow = loudness;
  if (!hz) return;
  const uint32_t top = 2000000UL / hz;
  HwPWM2.setClockDiv(PWM_PRESCALER_PRESCALER_DIV_8);  // 2 MHz
  HwPWM2.setMaxValue(top);
  HwPWM2.addPin(PIN_SPEAKER);
  HwPWM2.begin();
  HwPWM2.writePin(PIN_SPEAKER, top * loudness * loudness / 200, false);
}

// The tone of the beeps that are being played, or 0
uint16_t beepTone(uint32_t now) {
  if (!beeps) return 0;
  uint32_t t = now - beepsSince;
  for (const Beep* b = beeps; b->ms; b++) {
    if (t < b->ms) return b->hz;
    t -= b->ms;
  }
  beeps = nullptr;
  return 0;
}

// A short press is told when the button is let go. A long one after five seconds.
void lookAtButton(uint32_t now) {
  static bool down = false;
  static uint32_t downSince = 0;
  const bool isDown = digitalRead(PIN_BUTTON) == LOW;
  if (isDown && !down) {
    downSince = now;
    taskENTER_CRITICAL();
    hushedNow = ringer.hush(now);  // at once, and not when the button is let go
    taskEXIT_CRITICAL();
  } else if (isDown && now - downSince >= 5000 && now - downSince < 5100) {
    heldLong = true;
    downSince = now - 5100;
  } else if (!isDown && down && now - downSince >= 40 && now - downSince < 2000) {
    pressed = true;
  }
  down = isDown;
}

// Runs every 20 ms.
void frontTask() {
  const uint32_t now = millis();
  lookAtButton(now);
  Sound playing = kNoSound;
  taskENTER_CRITICAL();
  const uint16_t ringing = stopped ? 0 : ringer.tone(now, quietNights, playing);
  const uint16_t beep = playing == kSiren ? 0 : beepTone(now);
  const bool trouble = ringer.any();
  taskEXIT_CRITICAL();
  speaker(beep ? beep : ringing, playing == kSiren ? 10 : volume);
  // Fast: sounding. A flash every two seconds: over or silenced, but still so. On: a fault.
  const bool light = playing != kNoSound ? now / 150 % 2 : trouble ? now % 2000 < 100 : radioFault || static_cast<int32_t>(flashUntil - now) > 0;
  digitalWrite(PIN_LIGHT, light && !stopped ? HIGH : LOW);
  delay(20);
}

// ---------- Listening ----------

void takeReport(const sensorlink::Report& report, float snrDb, float rssiDbm, bool withHome) {
  if (report.nodeId == settings.nodeId) return;
  const uint32_t now = millis();
  const HeardSensor* s = heard.report(report, snrDb, rssiDbm, now, withHome);
  if (!s) return;
  flashUntil = now + 60;
  taskENTER_CRITICAL();
  const bool began = ringer.heard(report, choices, now);
  taskEXIT_CRITICAL();
  LOG("%s %04X, %.0f dB%s\n", sensorlink::productName(report.product), report.nodeId, static_cast<double>(snrDb), began ? ", sounds" : "");
}

void listen() {
  static Listener::Message message;
  if (!listener.next(message, linkKey())) return;
  if (message.isReport) return takeReport(message.report, message.snrDb, message.rssiDbm, message.withHome);
  if (message.answer.nodeId == settings.nodeId) return;
  const HeardSensor* s = heard.answer(message.answer, millis(), message.withHome);
  if (!s) return;
  LOG("Missed a report of %04X, %u in a row\n", s->id, s->missedInARow);
  if (s->missedInARow == 3 && !quietNights) play(BEEPS_WEAK);  // a better place is needed
}

// ---------- Sensors that went silent ----------

// Every second. Not while the radio is broken or the battery is empty: then it is this unit that is deaf.
void lookForSilence() {
  static uint32_t lookedAt = 0, savedAt = 0;
  static bool unsaved = false, wasDeaf = false;
  const uint32_t now = millis();
  if (now - lookedAt < 1000) return;
  lookedAt = now;
  const bool deaf = stopped || !radioReady;
  if (wasDeaf && !deaf) heard.startAgain(now);
  wasDeaf = deaf;
  if (deaf) return;
  heard.judge(now);
  for (size_t i = 0; i < HeardSensors::kPlaces; i++) {
    const HeardSensor& s = heard[i];
    if (!s.id) continue;
    const Sound sound = s.silent ? choices.soundForSilence(s.id, HeardSensors::looksAfterPeople(s.product)) : kNoSound;
    taskENTER_CRITICAL();
    const bool began = ringer.silent(s.id, sound, now);
    taskEXIT_CRITICAL();
    if (began) LOG("%04X went silent\n", s.id);
  }
  // Kept through a restart, so that a sensor that died during a power cut is missed as well.
  if (heard.changed()) unsaved = true;
  if (!unsaved || now - savedAt < 60000) return;
  static KnownSensors known;
  heard.keep(known);
  unsaved = !writeFile(KNOWN_FILE, &known, sizeof(known));
  savedAt = now;
}

void loadKnownSensors() {
  static KnownSensors known;
  if (readFile(KNOWN_FILE, &known, sizeof(known)) && known.believable()) heard.remember(known, millis());
}

// ---------- LoRaWAN ----------

// The radio listens to the gateway all the time (Class C), so a downlink arrives within seconds.
void listenToGateway() {
  static uint8_t down[RADIOLIB_LORAWAN_MAX_PAYLOAD_SIZE];
  size_t size = 0;
  if (lorawan.getDownlinkClassC(down, &size) <= RADIOLIB_ERR_NONE || size == 0) return;
  sensorlink::Answer wanted;
  if (!sensorlink::decodeDownlink(down, size, wanted)) return;
  silentUplinks = 1;  // heard from the network
  takeSettings(wanted.settings);
  if (wanted.command == sensorlink::kUseReceiver) switchLink(kHomeReceiver, true);
}

bool tellGateway(const sensorlink::Report& report) {
  const bool wasIn = lorawan.isActivated();
  if (!joinLorawan()) return false;
  if (!wasIn) lorawan.setClass(RADIOLIB_LORAWAN_CLASS_C);
  return reportToGateway(report);
}

// ---------- Telling the receiver that the buzzer is alive ----------

uint32_t toldAt = 0, tellAfterMs = 3000;

bool chargerGives5V() { return NRF_POWER->USBREGSTATUS & POWER_USBREGSTATUS_VBUSDETECT_Msk; }

// Also brings changed settings from the receiver.
bool tell() {
  if (!radioReady) radioReady = startRadio();
  sensorlink::Report report;
  report.nodeId = settings.nodeId;
  report.sequence = nextSequence();
  report.product = PRODUCT;
  report.batteryMv = readBatteryMv();
  report.values.add(sensorlink::kMainsOn, chargerGives5V());
  report.values.add(sensorlink::kSwitchedOn, setting(sensorlink::kSwitchOn));
  if (digitalRead(PIN_CHARGE_STATUS) == LOW) report.flags |= sensorlink::kCharging;
  if (report.batteryMv < BATTERY_SAVE_MV) report.flags |= sensorlink::kBatteryLow;
  if (justRestarted) report.flags |= sensorlink::kRestarted;
  if (settings.hasAppKey) report.flags |= sensorlink::kLorawanReady;

  const bool viaLorawan = settings.link == kLorawan;
  const bool delivered = radioReady && (viaLorawan ? tellGateway(report) : reportToReceiver(report));
  if (delivered) {
    justRestarted = false;
    failuresInARow = 0;
    if (settings.onTrial) {
      settings.onTrial = 0;
      saveSettings(settings);
    }
  } else {
    if (failuresInARow < UINT16_MAX) failuresInARow++;
    if (settings.onTrial && failuresInARow >= 6) switchLink(viaLorawan ? kHomeReceiver : kLorawan, false);
    // In case it is the radio itself: set it up again.
    if (!viaLorawan && failuresInARow % 3 == 0) radioReady = startRadio();
  }
  if (!viaLorawan) radioReady = radioReady && listener.start();
  radioFault = !radioReady;

  tellAfterMs = sensorlink::spreadMs(setting(sensorlink::kPeriodS), random(INT32_MAX));
  if (!radioReady) tellAfterMs = 60000;
  else if (!delivered && failuresInARow < 4 && tellAfterMs > 120000) tellAfterMs = 120000;
  // New settings came: say so at once. Then the receiver does not send them again.
  if (reportSoon) tellAfterMs = 1000;
  reportSoon = false;
  if (viaLorawan) {
    const uint32_t allowedMs = lorawan.timeUntilUplink();
    if (allowedMs > tellAfterMs) tellAfterMs = allowedMs;
  }
  toldAt = millis();
  return delivered;
}

// ---------- Settings and choices ----------

void loadChoices() {
  if (!readFile(CHOICES_FILE, &choices, sizeof(choices)) || !choices.believable()) choices.clear(FIRST_VOLUME);
  volume = choices.volume;
}

bool saveChoices() {
  volume = choices.volume;
  return writeFile(CHOICES_FILE, &choices, sizeof(choices));
}

// Settings can change by radio and over USB.
void followSettings() {
  quietNights = !setting(sensorlink::kBuzzer);
  static bool on = false;
  const bool wanted = setting(sensorlink::kSwitchOn);
  if (wanted == on) return;
  on = wanted;
  taskENTER_CRITICAL();
  ringer.switchOn(on, millis());
  taskEXIT_CRITICAL();
}

void obeyButton() {
  if (heldLong) {
    heldLong = pressed = false;
    Ringer::Trouble last;
    taskENTER_CRITICAL();
    const bool found = ringer.lastBegan(millis(), last);
    taskEXIT_CRITICAL();
    // A siren can't be put away in passing, only over USB.
    if (!found || last.sound == kSiren || !choices.choose(last.id, last.code, kNoSound) || !saveChoices()) return play(BEEPS_NO);
    taskENTER_CRITICAL();
    ringer.remove(last.id, last.code);
    taskEXIT_CRITICAL();
    return play(BEEPS_NEVER_AGAIN);
  }
  if (!pressed) return;
  pressed = false;
  if (setting(sensorlink::kSwitchOn)) {
    settings.product.change(sensorlink::kSwitchOn, 0);
    saveSettings(settings);
    describeNext = true;
    tell();
  } else if (!hushedNow) {
    play(tell() ? BEEPS_YES : BEEPS_NO);  // a test of the speaker and the radio
  }
}

// ---------- Set-up over USB ----------

const char* sensorName(uint16_t id) {
  const HeardSensor* s = heard.find(id);
  return s && s->product ? sensorlink::productName(s->product) : "Sensor";
}

void showHeard() {
  bool any = false;
  for (size_t i = 0; i < HeardSensors::kPlaces; i++) {
    const HeardSensor& s = heard[i];
    if (!s.id) continue;
    any = true;
    if (s.silent) Serial.printf("%04X  SILENT: %s\n", s.id, SOUND_NAMES[choices.soundForSilence(s.id, HeardSensors::looksAfterPeople(s.product))]);
    if (!s.hasReport && !s.missed) {
      Serial.printf("%04X  %-13s not heard since this buzzer started\n", s.id, sensorName(s.id));
      continue;
    }
    if (!s.hasReport) {
      Serial.printf("%04X  only the receiver's answers were heard, not the sensor itself\n", s.id);
      continue;
    }
    Serial.printf("%04X  %-13s %lu min ago, signal %.0f dB above noise, %u missed\n", s.id, sensorName(s.id), static_cast<unsigned long>((millis() - s.heardAt) / 60000), static_cast<double>(s.snrDb), s.missed);
    for (size_t v = 0; v < s.latest.values.count; v++) {
      const sensorlink::Item& item = s.latest.values.list[v];
      const sensorlink::ValueKind* k = sensorlink::valueKind(item.code);
      if (k && k->yesNo) Serial.printf("        %-14s %-4s %s\n", k->name, item.value ? "yes" : "no", SOUND_NAMES[choices.soundFor(s.id, item.code)]);
    }
  }
  if (!any) Serial.println("No sensor was heard yet.");
}

void showChoices() {
  Serial.printf("volume %u\n", choices.volume);
  for (size_t i = 0; i < choices.count; i++) {
    const Rule& r = choices.rules[i];
    const sensorlink::ValueKind* k = sensorlink::valueKind(r.code);
    const char* const what = r.code == kSilentCode ? SILENT_NAME : k ? k->name : "all";
    if (r.id) Serial.printf("sound %04X %s %s\n", r.id, what, SOUND_NAMES[r.sound]);
    else Serial.printf("sound all %s %s\n", what, SOUND_NAMES[r.sound]);
  }
  Serial.println("Everything else sounds as in the README.");
}

void showBuzzerHelp() {
  Serial.println("heard                the sensors that were heard, and the sound of each reading");
  Serial.println("sounds               what was chosen");
  Serial.println("sound 4A2F open chime   choose: a sensor or all, a reading or all, and");
  Serial.println("                     siren, ring, chime, none, or usual to forget the choice");
  Serial.println("sound all silent chime  the same for a sensor that is not heard any more");
  Serial.println("forget 4A2F          a sensor that is not used any more");
  Serial.println("volume 1..10         of everything but the siren");
  Serial.println("play siren           hear a sound (siren, ring or chime)");
}

bool chooseSound(char* words) {
  char* const who = strtok(words, " ");
  char* const what = strtok(nullptr, " ");
  char* const which = strtok(nullptr, " ");
  if (!who || !what || !which) return false;
  uint16_t id = 0;
  if (strcmp(who, "all")) {
    uint8_t bytes[2];
    if (!sensorlink::parseHex(who, bytes, sizeof(bytes))) return false;
    id = bytes[0] << 8 | bytes[1];
    if (!id) return false;
  }
  uint8_t code = 0;
  if (!strcmp(what, SILENT_NAME)) {
    code = kSilentCode;
  } else if (strcmp(what, "all")) {
    for (const sensorlink::ValueKind& k : sensorlink::kValueKinds) if (k.yesNo && !strcmp(k.name, what)) code = k.code;
    if (!code) return false;
  }
  if (!strcmp(which, "usual")) {
    choices.forget(id, code);
    return saveChoices();
  }
  for (uint8_t s = kNoSound; s <= kSiren; s++) {
    if (!strcmp(which, SOUND_NAMES[s])) return choices.choose(id, code, static_cast<Sound>(s)) && saveChoices();
  }
  return false;
}

bool forgetSensor(const char* who) {
  uint8_t bytes[2];
  if (!sensorlink::parseHex(who, bytes, sizeof(bytes))) return false;
  const uint16_t id = bytes[0] << 8 | bytes[1];
  if (!heard.forget(id)) return false;
  taskENTER_CRITICAL();
  ringer.removeAll(id);
  taskEXIT_CRITICAL();
  return true;
}

bool playSound(const char* name) {
  // Built from the same tones, 50 ms each
  static Beep test[61];
  for (uint8_t s = kChime; s <= kSiren; s++) {
    if (strcmp(name, SOUND_NAMES[s])) continue;
    taskENTER_CRITICAL();
    beeps = nullptr;
    taskEXIT_CRITICAL();
    for (int i = 0; i < 60; i++) test[i] = {toneOf(static_cast<Sound>(s), i * 50), 50};
    test[60] = {0, 0};
    return play(test), true;
  }
  return false;
}

bool obeyLine(char* line) {
  if (!strcmp(line, "heard")) return showHeard(), true;
  if (!strcmp(line, "sounds")) return showChoices(), true;
  if (!strncmp(line, "sound ", 6)) return chooseSound(line + 6);
  if (!strncmp(line, "forget ", 7)) return forgetSensor(line + 7);
  if (!strncmp(line, "play ", 5)) return playSound(line + 5);
  if (!strncmp(line, "volume ", 7)) {
    const long wanted = atol(line + 7);
    if (wanted < 1 || wanted > 10) return false;
    choices.volume = wanted;
    return saveChoices() && playSound("chime");
  }
  if (!strcmp(line, "help")) showBuzzerHelp();
  if (!strcmp(line, "defaults")) {
    choices.clear(FIRST_VOLUME);
    if (!saveChoices()) return false;
  }
  return obey(line);  // what every sensor understands
}

// Unlike a sensor, the buzzer goes on listening while somebody has the serial port open.
void lookAtUsb() {
  static bool open = false, changed = false;
  static char line[96];
  static size_t length = 0;
  if (!Serial) {
    if (open && changed) restart();  // the link, the keys and the number count from a start
    open = false;
    return;
  }
  if (!open) {
    open = true;
    length = 0;
    Serial.println("\nRemote buzzer. Type help and press Enter.");
    showSettings();
  }
  while (Serial.available()) {
    const char c = Serial.read();
    if (c != '\n' && c != '\r') {
      if (length < sizeof(line) - 1) line[length++] = c;
      continue;
    }
    while (length > 0 && line[length - 1] == ' ') length--;
    line[length] = 0;
    if (length == 0) continue;
    length = 0;
    const Settings before = settings;
    uint8_t keyBefore[sizeof(LINK_KEY)];
    memcpy(keyBefore, linkKey(), sizeof(keyBefore));
    Serial.println(obeyLine(line) ? "OK" : "Not understood. Type help.");
    if (memcmp(&before, &settings, sizeof(settings))) changed = describeNext = true;
    if (memcmp(keyBefore, linkKey(), sizeof(keyBefore))) {
      heard.forgetKeys();
      changed = true;
    }
  }
}

// ---------- Battery ----------

// Without power from the charger: beeps when the battery gets low, and stops before it is harmed.
void lookAtBattery() {
  static uint32_t lookedAt = 0, beepedAt = 0;
  if (millis() - lookedAt < 60000) return;
  lookedAt = millis();
  const bool charger = chargerGives5V();
  const uint16_t mv = readBatteryMv();
  if (stopped) {
    if (!charger && mv < BATTERY_SAVE_MV) return;
    stopped = false;
    if (settings.link == kHomeReceiver) radioReady = startRadio() && listener.start();
    else restart();
    tellAfterMs = 0;
    return;
  }
  if (charger) return;
  if (mv < BATTERY_STOP_MV) {
    tell();  // the receiver learns that the battery is low
    stopped = true;
    radio.sleep();
  } else if (mv < BATTERY_SAVE_MV && millis() - beepedAt >= 600000UL) {
    beepedAt = millis();
    play(BEEPS_LOW_BATTERY);
  }
}

// ---------- Start and loop ----------

void prepareSensor() {
  pinMode(PIN_SPEAKER, OUTPUT);
  digitalWrite(PIN_SPEAKER, LOW);
  pinMode(PIN_LIGHT, OUTPUT);
  digitalWrite(PIN_LIGHT, LOW);
  pinMode(PIN_BUTTON, INPUT_PULLUP);
  pinMode(PIN_CHARGING_CURRENT, OUTPUT);
  digitalWrite(PIN_CHARGING_CURRENT, LOW);  // charge with 100 mA and not 50
}

// sensor_node.h wants this for runNode(), which the buzzer does not use.
void measure(sensorlink::Report&, float) {}

// If the loop ever stops, the chip starts again after two minutes. Uploading a new program has to
// fit into that time too, because the watchdog goes on through a restart by software.
void startWatchdog() {
  NRF_WDT->CONFIG = WDT_CONFIG_SLEEP_Run << WDT_CONFIG_SLEEP_Pos;
  NRF_WDT->CRV = 120 * 32768 - 1;
  NRF_WDT->RREN = WDT_RREN_RR0_Msk;
  NRF_WDT->TASKS_START = 1;
}

void setup() {
  beginNode();
  loadChoices();
  loadKnownSensors();
  radioFault = !radioReady;
  if (settings.link != kLorawan && radioReady) listener.start();
  startWatchdog();
  Scheduler.startLoop(frontTask, 1024, TASK_PRIO_NORMAL, "front");
  toldAt = millis();
}

void loop() {
  NRF_WDT->RR[0] = WDT_RR_RR_Reload;
  lookAtUsb();
  lookAtBattery();
  if (stopped) {
    lookForSilence();  // notes that nobody listens now
    return delay(100);
  }
  if (settings.link == kLorawan) listenToGateway();
  else if (radioReady) listen();
  if (settings.link != kLorawan) lookForSilence();
  followSettings();
  obeyButton();
  if (reportSoon) {
    reportSoon = false;
    toldAt = millis();
    tellAfterMs = 1000;
  }
  if (millis() - toldAt >= tellAfterMs) tell();
  delay(5);
}
