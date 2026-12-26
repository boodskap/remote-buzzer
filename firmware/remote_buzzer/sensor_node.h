// Everything that a battery sensor on a XIAO nRF52840 with a Wio-SX1262 radio has in common:
// sleeping, the battery, the home receiver, LoRaWAN, and settings over USB or by radio.
// A product adds its own sketch with measure(), and its own config.h. The same file is used
// by every product.
#pragma once
#include <Adafruit_LittleFS.h>
#include <Adafruit_TinyUSB.h>
#include <Arduino.h>
#include <InternalFileSystem.h>
#include <RadioLib.h>
#include <SPI.h>
#include <nrf_sdm.h>

#include "config.h"
#include "sensor_link.h"

// ---------- Time ----------

// The board's own millis() jumps ahead by 28 hours every seven weeks: it counts 1024 ticks a second,
// and starts again when the ticks do, not when the milliseconds are used up. A pump would seem to
// have run for more than a day. This one wraps evenly, so the difference of two times is always right.
// It has to be asked at least once in seven weeks, which sleepFor() does. It works in interrupts too.
uint32_t evenMillis() {
  static uint32_t lastTicks = 0, wraps = 0;
  const uint32_t mask = taskENTER_CRITICAL_FROM_ISR();
  const uint32_t ticks = xTaskGetTickCount();
  if (ticks < lastTicks) wraps++;
  lastTicks = ticks;
  const uint32_t ms = static_cast<uint32_t>((static_cast<uint64_t>(wraps) << 32 | ticks) * 1000 / configTICK_RATE_HZ);
  taskEXIT_CRITICAL_FROM_ISR(mask);
  return ms;
}
#define millis() evenMillis()

// ---------- Watchdog ----------

// If the program ever hangs, the chip starts it again after a quarter of an hour. Once started, the
// watchdog can't be stopped or changed, also not by a restart. The time is long enough to load a new
// program over USB. A product that needs a faster one starts its own before the first runNode(), on
// channel 0. Then the one here does nothing, so it can't hide that the product's own task has stopped.
constexpr uint32_t NODE_WATCHDOG_S = 900;
constexpr uint8_t NODE_WATCHDOG_CHANNEL = 7;

void startNodeWatchdog() {
  if (NRF_WDT->RUNSTATUS) return;
  NRF_WDT->CONFIG = WDT_CONFIG_SLEEP_Run << WDT_CONFIG_SLEEP_Pos;
  NRF_WDT->CRV = NODE_WATCHDOG_S * 32768UL - 1;
  NRF_WDT->RREN = 1UL << NODE_WATCHDOG_CHANNEL;
  NRF_WDT->TASKS_START = 1;
}

// Tells the watchdog that the program still runs. A sketch has to call this in any loop of its own
// that can go on for many minutes.
void stillRunning() { NRF_WDT->RR[NODE_WATCHDOG_CHANNEL] = WDT_RR_RR_Reload; }

// ---------- USB ----------

// A solar panel or a phone charger gives 5 V at the USB pin without any computer behind it. The chip
// then keeps its USB part and the fast crystal clock running for nothing. So when no computer has
// answered for a minute, the USB part goes to rest. It looks again for a few seconds every ten
// minutes, and at once when the 5 V go and come back, or after a restart.
extern "C" void tusb_hal_nrf_power_event(uint32_t event);  // of the USB library: 0 power came, 1 gone, 2 ready

struct UsbRest {
  enum Do : uint8_t { kNothing, kRest, kWake };
  static constexpr uint32_t WAIT_MS = 60000, LOOK_MS = 6000, EVERY_MS = 600000;
  uint32_t since = 0;        // when the 5 V came, or a computer was last there, or when it went to rest
  uint32_t waitMs = WAIT_MS;

  Do look(bool power, bool running, bool computer, uint32_t now) {
    if (!power || computer) {
      since = now;
      waitMs = WAIT_MS;
    } else if (running && now - since >= waitMs) {
      since = now;
      return kRest;
    } else if (!running && now - since >= EVERY_MS) {
      since = now;
      waitMs = LOOK_MS;
      return kWake;
    }
    return kNothing;
  }
};

void lookAfterUsb() {
  // Products that use Bluetooth: Nordic's Bluetooth program owns the power interrupt while it is on
  uint8_t bluetooth = 0;
  sd_softdevice_is_enabled(&bluetooth);
  if (bluetooth) return;

  static UsbRest rest;
  constexpr uint32_t READY = POWER_USBREGSTATUS_VBUSDETECT_Msk | POWER_USBREGSTATUS_OUTPUTRDY_Msk;
  const bool computer = TinyUSBDevice.mounted() && !TinyUSBDevice.suspended();
  // The 5 V must not go in the middle of a change, so that news has to wait
  NVIC_DisableIRQ(POWER_CLOCK_IRQn);
  const bool power = (NRF_POWER->USBREGSTATUS & READY) == READY;
  const UsbRest::Do what = rest.look(power, NRF_USBD->ENABLE, computer, millis());
  if (what == UsbRest::kRest) tusb_hal_nrf_power_event(1);
  if (what == UsbRest::kWake) {
    tusb_hal_nrf_power_event(0);
    tusb_hal_nrf_power_event(2);
  }
  NVIC_EnableIRQ(POWER_CLOCK_IRQn);
}

// ---------- What the product's sketch has to give ----------

// Called once after power-up, before anything else: put the product's pins in order.
void prepareSensor();
// Takes a measurement and adds it to report.values, the most important value first. Leaves out
// what could not be measured. chipC is the temperature of the chip, close to that in the housing.
void measure(sensorlink::Report& report, float chipC);
// PRODUCT and PRODUCT_SETTINGS are in config.h.

// ---------- What it may give, if it needs to ----------

// Asked every SLEEP_STEP_MS while the sensor sleeps. True ends the sleep, so that a leak or a
// stopped pump is told at once. Keep it quick. It has to turn false again once it was reported.
bool reportNow() __attribute__((weak));
// Called after each round, with whether the report arrived.
void reported(bool delivered) __attribute__((weak));
// Called just before the sensor starts again, to save counts that are only in memory.
void beforeRestart() __attribute__((weak));
// For units that have a key of their own, in place of LINK_KEY: 16 bytes.
const uint8_t* ownKey() __attribute__((weak));
// For units with a supply of their own, which listen between their reports. Called every
// SLEEP_STEP_MS, with first = true after each report, when the radio has to be told to listen
// again. If it is there, the radio stays on.
void whileWaiting(bool first) __attribute__((weak));
// Further lines of the set-up over USB: the word, and what follows it. True if it was understood.
bool obeyToo(const char* word, char* value) __attribute__((weak));
void helpToo() __attribute__((weak));

#ifndef SLEEP_STEP_MS
#define SLEEP_STEP_MS 2000  // define it in config.h to look more often, at the cost of battery
#endif
#ifndef REPORT_TRIES
#define REPORT_TRIES 3  // at the home receiver. Fewer if the product can't wait: each may take 4 s
#endif

// ---------- Pins ----------

// Wio-SX1262 for XIAO (the version with pin headers)
constexpr uint8_t PIN_LORA_CS = D4, PIN_LORA_IRQ = D1, PIN_LORA_RESET = D2, PIN_LORA_BUSY = D3, PIN_LORA_RXEN = D5;
// Fixed on the XIAO board, by Arduino pin number
constexpr uint8_t PIN_BATTERY_SENSE_ENABLE = 14;  // P0.14
constexpr uint8_t PIN_CHARGE_STATUS = 23;         // P0.17, LOW while charging

SX1262 radio = new Module(PIN_LORA_CS, PIN_LORA_IRQ, PIN_LORA_RESET, PIN_LORA_BUSY);
LoRaWANNode lorawan(&radio, &LORAWAN_REGION, LORAWAN_SUB_BAND);

// ---------- Settings, kept in the chip's own flash ----------

enum Link : uint8_t { kHomeReceiver = 0, kLorawan = 1 };

struct Settings {
  uint8_t version;
  uint8_t link;      // one of Link
  uint8_t onTrial;   // 1 after a switch by radio, until the new link has worked once
  uint8_t hasAppKey, hasNwkKey;
  uint16_t nodeId;   // this sensor's number at the home receiver
  uint64_t joinEui, devEui;
  uint8_t appKey[16], nwkKey[16];
  sensorlink::Items<sensorlink::kMaxSettings> product;  // the ones that sensor_link.h names
};
struct SavedSettings {
  Settings settings;
  uint32_t check;
};
constexpr uint8_t SETTINGS_VERSION = 2;
constexpr const char* SETTINGS_FILE = "/settings";
constexpr const char* RESTARTS_FILE = "/restarts";
constexpr const char* NONCES_FILE = "/nonces";
constexpr const char* HOME_KEY_FILE = "/homekey";

bool readFile(const char* name, void* data, size_t size) {
  Adafruit_LittleFS_Namespace::File file(InternalFS);
  if (!file.open(name, Adafruit_LittleFS_Namespace::FILE_O_READ)) return false;
  const bool good = file.size() == size && file.read(data, size) == static_cast<int>(size);
  file.close();
  return good;
}

// Writes a new file and then puts it in the old one's place, so that losing power half way
// leaves the old one whole.
bool writeFile(const char* name, const void* data, size_t size) {
  constexpr const char* fresh = "/new";
  InternalFS.remove(fresh);
  Adafruit_LittleFS_Namespace::File file(InternalFS);
  if (!file.open(fresh, Adafruit_LittleFS_Namespace::FILE_O_WRITE)) return false;
  const bool good = file.write(static_cast<const uint8_t*>(data), size) == size;
  file.close();
  return good && InternalFS.rename(fresh, name);
}

uint32_t checkOf(const Settings& s) {
  const uint8_t key[16] = {};  // only finds damage, so it needs no secret
  return static_cast<uint32_t>(sensorlink::siphash24(key, reinterpret_cast<const uint8_t*>(&s), sizeof(s)));
}

void useDefaults(Settings& s) {
  memset(static_cast<void*>(&s), 0, sizeof(s));
  s.version = SETTINGS_VERSION;
  for (const sensorlink::Item& item : PRODUCT_SETTINGS) s.product.add(item.code, item.value);
  // Every chip has its own random number. It gives each sensor its own names without any setup.
  const uint64_t chip = static_cast<uint64_t>(NRF_FICR->DEVICEID[1]) << 32 | NRF_FICR->DEVICEID[0];
  s.nodeId = static_cast<uint16_t>(chip ^ chip >> 16 ^ chip >> 32 ^ chip >> 48);
  if (s.nodeId == 0) s.nodeId = 1;
  // "Locally administered": a name that no manufacturer has been given
  s.devEui = (chip & ~(0x03ULL << 56)) | (0x02ULL << 56);
}

bool saveSettings(const Settings& s) {
  static SavedSettings saved;
  memcpy(static_cast<void*>(&saved.settings), &s, sizeof(s));
  saved.check = checkOf(s);
  return writeFile(SETTINGS_FILE, &saved, sizeof(saved));
}

void loadSettings(Settings& s) {
  static SavedSettings saved;
  if (!readFile(SETTINGS_FILE, &saved, sizeof(saved)) || saved.settings.version != SETTINGS_VERSION || saved.check != checkOf(saved.settings)) return useDefaults(s);
  useDefaults(s);
  // Settings that this program does not have are dropped, and new ones keep their first value.
  const sensorlink::Items<sensorlink::kMaxSettings> fresh = s.product;
  memcpy(static_cast<void*>(&s), &saved.settings, sizeof(s));
  s.product = fresh;
  for (size_t i = 0; i < saved.settings.product.count; i++) s.product.change(saved.settings.product.list[i].code, saved.settings.product.list[i].value);
}

// Counts this restart and returns the number.
uint16_t countRestart() {
  uint16_t restarts = 0;
  readFile(RESTARTS_FILE, &restarts, sizeof(restarts));
  restarts++;
  writeFile(RESTARTS_FILE, &restarts, sizeof(restarts));
  return restarts;
}

// ---------- State ----------

Settings settings;
uint32_t sequence = 0;
int8_t powerDbm = POWER_START_DBM;
bool radioReady = false;
bool justRestarted = true;
bool describeNext = true;  // send the settings with the next report
bool reportSoon = false;   // new settings came: show their effect without waiting a whole period
uint16_t failuresInARow = 0;

int32_t setting(uint8_t code) { return settings.product.get(code, 0); }

// Messages for whoever has the USB serial port open. Nobody there: nothing is sent.
#define LOG(...) do { if (Serial) Serial.printf(__VA_ARGS__); } while (0)

[[noreturn]] void restart() {
  if (beforeRestart) beforeRestart();
  Serial.flush();
  delay(50);
  NVIC_SystemReset();
  while (true) {}
}

// The XIAO's spare flash chip draws current unless it is told to sleep.
void sleepFlashChip() {
  const uint32_t cs = 25, clock = 21, data = 20;  // P0.25, P0.21, P0.20
  nrf_gpio_cfg_output(cs);
  nrf_gpio_cfg_output(clock);
  nrf_gpio_cfg_output(data);
  nrf_gpio_pin_set(cs);
  nrf_gpio_pin_clear(clock);
  delayMicroseconds(50);
  nrf_gpio_pin_clear(cs);
  for (int bit = 7; bit >= 0; bit--) {
    nrf_gpio_pin_write(data, (0xB9 >> bit) & 1);  // "deep power-down"
    nrf_gpio_pin_set(clock);
    delayMicroseconds(1);
    nrf_gpio_pin_clear(clock);
  }
  nrf_gpio_pin_set(cs);
}

uint16_t readBatteryMv() {
  // Leave the enable pin LOW: with it HIGH the battery voltage could reach the ADC pin undivided.
  uint32_t sum = 0;
  for (int i = 0; i < 16; i++) sum += analogRead(PIN_VBAT);
  // 3.0 V reference, 12 bits, divider of 1 M over 510 k
  return static_cast<uint16_t>(sum / 16.0f * 3000.0f / 4096.0f * (1510.0f / 510.0f));
}

bool startRadio() {
  ConfigLoRa_t lora;
  lora.frequency = LORA_HZ;
  lora.bandwidth = LORA_BANDWIDTH_HZ;
  lora.spreadingFactor = LORA_SPREADING;
  lora.codingRate = LORA_CODING;
  lora.syncWord = LORA_SYNC;
  lora.preambleLength = LORA_PREAMBLE;
  lora.power = powerDbm;
  radio.tcxoVoltage = RadioLibTCXOVoltage_t::Voltage1V8;
  const int state = radio.begin(lora);
  if (state != RADIOLIB_ERR_NONE) {
    LOG("Radio not found, error %d\n", state);
    return false;
  }
  radio.setDio2AsRfSwitch(true);
  radio.setRfSwitchPins(PIN_LORA_RXEN, RADIOLIB_NC);
  radio.setCRC(2);
  return true;
}

// Moves to the other link. onTrial: it was asked for by radio, so if the new link never works
// the sensor goes back by itself instead of being lost on top of a tank.
void switchLink(Link link, bool onTrial) {
  settings.link = link;
  settings.onTrial = onTrial;
  if (saveSettings(settings)) restart();
}

// Keeps settings that came by radio. Only a real change is written, to spare the flash.
void takeSettings(const sensorlink::Items<sensorlink::kMaxSettings>& wanted) {
  bool changed = false;
  for (size_t i = 0; i < wanted.count; i++) {
    const sensorlink::Item& item = wanted.list[i];
    const sensorlink::Item* mine = settings.product.find(item.code);
    if (!mine || mine->value == item.value || !sensorlink::settingInRange(item.code, item.value)) continue;
    settings.product.change(item.code, item.value);
    changed = true;
  }
  if (wanted.count) describeNext = true;  // tell what became of it
  if (!changed) return;
  saveSettings(settings);
  reportSoon = true;
}

// ---------- Home receiver ----------

// The key of the home, which its receiver shows on its page. Without it a sensor speaks with LINK_KEY.
struct SavedHomeKey {
  uint8_t key[16];
  uint32_t check;
};
SavedHomeKey homeKey;
bool hasHomeKey = false;

uint32_t checkOfHomeKey(const uint8_t key[16]) {
  const uint8_t what[] = {'h', 'o', 'm', 'e'};
  return static_cast<uint32_t>(sensorlink::siphash24(key, what, sizeof(what)));
}

void loadHomeKey() { hasHomeKey = readFile(HOME_KEY_FILE, &homeKey, sizeof(homeKey)) && homeKey.check == checkOfHomeKey(homeKey.key); }

bool forgetHomeKey() {
  InternalFS.remove(HOME_KEY_FILE);
  hasHomeKey = false;
  return !InternalFS.exists(HOME_KEY_FILE);
}

bool saveHomeKey(const char* digits) {
  SavedHomeKey next;
  if (!sensorlink::parseHex(digits, next.key, sizeof(next.key))) return false;
  next.check = checkOfHomeKey(next.key);
  if (!writeFile(HOME_KEY_FILE, &next, sizeof(next))) return Serial.println("Could not write to the flash."), false;
  loadHomeKey();
  return hasHomeKey;
}

const uint8_t* linkKey() { return ownKey ? ownKey() : hasHomeKey ? homeKey.key : LINK_KEY; }

// Sends a report and waits for the receiver to answer it.
bool sendAndWait(sensorlink::Report& report, sensorlink::Answer& answer) {
  uint8_t out[sensorlink::kMaxReportSize], in[sensorlink::kMaxAnswerSize];
  report.powerDbm = powerDbm;
  const size_t size = sensorlink::encode(report, linkKey(), out);
  radio.standby();  // it sleeps between reports, and asleep it takes no settings
  radio.setOutputPower(powerDbm);
  if (size == 0 || radio.transmit(out, size) != RADIOLIB_ERR_NONE) return false;
  if (radio.receive(in, sizeof(in), ANSWER_WAIT_MS) != RADIOLIB_ERR_NONE) return false;
  const size_t length = radio.getPacketLength();
  if (length > sizeof(in) || !sensorlink::decode(in, length, linkKey(), answer)) return false;
  if (answer.nodeId != report.nodeId || answer.sequence != report.sequence) return false;
  powerDbm = sensorlink::nextPower(powerDbm, true, answer.snrDb, POWER_MIN_DBM, POWER_MAX_DBM);
  return true;
}

bool reportToReceiver(sensorlink::Report& report) {
  if (describeNext) report.settings = settings.product;
  for (int attempt = 0; attempt < REPORT_TRIES; attempt++) {
    if (attempt > 0) delay(random(400, 2500));
    sensorlink::Answer answer;
    if (sendAndWait(report, answer)) {
      describeNext = answer.describe;
      takeSettings(answer.settings);
      if (answer.command == sensorlink::kUseLorawan && settings.hasAppKey) {
        LOG("The receiver asked this sensor to use LoRaWAN\n");
        switchLink(kLorawan, true);
      }
      return true;
    }
    powerDbm = sensorlink::nextPower(powerDbm, false, 0, POWER_MIN_DBM, POWER_MAX_DBM);
  }
  return false;
}

// ---------- LoRaWAN gateway ----------

constexpr uint16_t LINK_CHECK_EVERY = 24;   // readings between two questions to the network
constexpr uint16_t REJOIN_AFTER_SILENT = 96;  // readings without a word from it before joining again
uint16_t silentUplinks = 0;

void startLorawan() {
  lorawan.setCallbackStorePersistence([](uint8_t* data, size_t size) { writeFile(NONCES_FILE, data, size); });
  lorawan.setCallbackRestorePersistence([](uint8_t* data, size_t size) {
    if (!readFile(NONCES_FILE, data, size)) memset(data, 0, size);
  });
  lorawan.beginOTAA(settings.joinEui, settings.devEui, settings.hasNwkKey ? settings.nwkKey : nullptr, settings.appKey);
  // The join counter must never go back, or the network refuses to let the sensor in.
  lorawan.loadBuffers();
}

bool joinLorawan() {
  if (lorawan.isActivated()) return true;
  // Each failed try uses a slower setting, which reaches further.
  lorawan.setDatarate(failuresInARow < 3 ? 3 - failuresInARow : 0);
  const int state = lorawan.activateOTAA();
  LOG("LoRaWAN join: %s (%d)\n", state == RADIOLIB_LORAWAN_NEW_SESSION ? "joined" : "not joined", state);
  if (state != RADIOLIB_LORAWAN_NEW_SESSION) return false;
  lorawan.setADR(true);
  lorawan.setDutyCycle(true, LORAWAN_AIRTIME_MS_PER_HOUR);
  silentUplinks = 0;
  return true;
}

bool reportToGateway(const sensorlink::Report& report) {
  if (!joinLorawan()) return false;
  uint8_t up[sensorlink::kMaxUplinkSize];
  // On a slow link only a short message is allowed, so the last values may have to stay behind.
  sensorlink::Report fitting = report;
  size_t size = sensorlink::encodeUplink(fitting, up, sizeof(up));
  while (size > lorawan.getMaxPayloadLen() && fitting.values.count > 1) {
    fitting.values.count--;
    size = sensorlink::encodeUplink(fitting, up, sizeof(up));
  }
  if (silentUplinks % LINK_CHECK_EVERY == 0) lorawan.sendMacCommandReq(RADIOLIB_LORAWAN_MAC_LINK_CHECK);

  static uint8_t down[RADIOLIB_LORAWAN_MAX_PAYLOAD_SIZE];
  size_t downSize = 0;
  const int state = lorawan.sendReceive(up, size, LORAWAN_PORT, down, &downSize);
  LOG("LoRaWAN send: %d\n", state);
  if (state < RADIOLIB_ERR_NONE) return false;
  if (state == RADIOLIB_ERR_NONE) {
    if (++silentUplinks >= REJOIN_AFTER_SILENT) lorawan.clearSession();
    return true;
  }
  silentUplinks = 1;  // heard: ask again after the next LINK_CHECK_EVERY readings
  sensorlink::Answer wanted;
  if (downSize > 0 && sensorlink::decodeDownlink(down, downSize, wanted)) {
    takeSettings(wanted.settings);
    if (wanted.command == sensorlink::kUseReceiver) {
      LOG("The gateway asked this sensor to use the home receiver\n");
      switchLink(kHomeReceiver, true);
    }
  }
  return true;
}

// ---------- Set-up over USB ----------

void printEui(uint64_t eui) { Serial.printf("%08lX%08lX\n", static_cast<unsigned long>(eui >> 32), static_cast<unsigned long>(eui)); }

void showSettings() {
  Serial.printf("link      %s\n", settings.link == kLorawan ? "lorawan" : "receiver");
  Serial.printf("id        %u (%s %04X on the receiver)\n", settings.nodeId, sensorlink::productName(PRODUCT), settings.nodeId);
  for (size_t i = 0; i < settings.product.count; i++) {
    const sensorlink::Item& item = settings.product.list[i];
    const sensorlink::SettingKind* k = sensorlink::settingKind(item.code);
    if (k) Serial.printf("set %s %ld   (%s, %s)\n", k->name, static_cast<long>(item.value), k->label, k->unit);
  }
  if (!ownKey) Serial.printf("key       %s\n", hasHomeKey ? "of your home" : "as published. The receiver's page says how to change it");
  Serial.print("joineui   ");
  printEui(settings.joinEui);
  Serial.print("deveui    ");
  printEui(settings.devEui);
  Serial.printf("appkey    %s\n", settings.hasAppKey ? "set" : "not set");
  Serial.printf("nwkkey    %s\n", settings.hasNwkKey ? "set (LoRaWAN 1.1)" : "not set (LoRaWAN 1.0)");
}

void showHelp() {
  Serial.println("show                 the settings");
  Serial.println("link receiver        send to the home receiver");
  Serial.println("link lorawan         send to a LoRaWAN gateway");
  Serial.println("id 1..65535          this sensor's number at the home receiver");
  Serial.println("set period_s 600     a setting, by the names that show prints");
  if (!ownKey) Serial.println("key 0123...          the key of your home, 32 hexadecimal digits; \"key none\" forgets it");
  Serial.println("joineui, deveui      16 hexadecimal digits");
  Serial.println("appkey, nwkkey       32 hexadecimal digits; \"nwkkey none\" for LoRaWAN 1.0");
  Serial.println("defaults             forget all of it");
  if (helpToo) helpToo();
  Serial.println("restart              start again with the new settings");
}

bool parseEui(const char* text, uint64_t& out) {
  uint8_t bytes[8];
  if (!sensorlink::parseHex(text, bytes, sizeof(bytes))) return false;
  out = 0;
  for (const uint8_t b : bytes) out = out << 8 | b;
  return true;
}

// Does one line of set-up. Returns false if the line makes no sense.
bool obey(char* line) {
  char* value = strchr(line, ' ');
  if (value) *value++ = 0;
  else value = line + strlen(line);
  Settings next = settings;
  const long number = atol(value);
  if (!strcmp(line, "show")) return showSettings(), true;
  if (!strcmp(line, "help")) return showHelp(), true;
  if (!strcmp(line, "restart")) restart();
  if (obeyToo && obeyToo(line, value)) return true;
  if (!strcmp(line, "key")) return !strcmp(value, "none") ? forgetHomeKey() : saveHomeKey(value);
  if (!strcmp(line, "defaults")) {
    forgetHomeKey();
    useDefaults(next);
  } else if (!strcmp(line, "link")) {
    if (!strcmp(value, "receiver")) {
      next.link = kHomeReceiver;
    } else if (!strcmp(value, "lorawan")) {
      if (!next.hasAppKey) return Serial.println("Set the appkey first."), false;
      next.link = kLorawan;
    } else {
      return false;
    }
    next.onTrial = 0;
  } else if (!strcmp(line, "id")) {
    if (number < 1 || number > 65535) return false;
    next.nodeId = number;
  } else if (!strcmp(line, "set")) {
    char* amount = strchr(value, ' ');
    if (!amount) return false;
    *amount++ = 0;
    const sensorlink::SettingKind* k = sensorlink::settingKind(value);
    const long wanted = atol(amount);
    if (!k || !sensorlink::settingInRange(k->code, wanted) || !next.product.change(k->code, wanted)) return false;
  } else if (!strcmp(line, "joineui")) {
    uint64_t eui;
    if (!parseEui(value, eui)) return false;
    next.joinEui = eui;
  } else if (!strcmp(line, "deveui")) {
    uint64_t eui;
    if (!parseEui(value, eui)) return false;
    next.devEui = eui;
  } else if (!strcmp(line, "appkey")) {
    if (!sensorlink::parseHex(value, next.appKey, sizeof(next.appKey))) return false;
    next.hasAppKey = 1;
  } else if (!strcmp(line, "nwkkey")) {
    next.hasNwkKey = strcmp(value, "none") != 0;
    if (!next.hasNwkKey) memset(next.nwkKey, 0, sizeof(next.nwkKey));
    else if (!sensorlink::parseHex(value, next.nwkKey, sizeof(next.nwkKey))) return false;
  } else {
    return false;
  }
  if (!saveSettings(next)) return Serial.println("Could not write to the flash."), false;
  settings = next;
  return true;
}

// Runs for as long as somebody has the serial port open, then starts again with the new settings.
void setUpOverUsb() {
  char line[96];
  size_t length = 0;
  Serial.printf("\n%s sensor. Type help and press Enter.\n", PRODUCT_NAME);
  showSettings();
  while (Serial) {
    stillRunning();
    if (!Serial.available()) {
      delay(10);
      continue;
    }
    const char c = Serial.read();
    if (c != '\n' && c != '\r') {
      if (length < sizeof(line) - 1) line[length++] = c;
      continue;
    }
    if (length == 0) continue;
    while (length > 0 && line[length - 1] == ' ') length--;
    line[length] = 0;
    length = 0;
    Serial.println(obey(line) ? "OK" : "Not understood. Type help.");
  }
  restart();
}

// Early reports over LoRaWAN may pass its hourly limit, but only a few: one an hour, and at most
// six saved up.
constexpr uint8_t MOST_EARLY_UPLINKS = 6;
uint8_t earlyUplinks = MOST_EARLY_UPLINKS;
uint32_t earlyUplinkAt = 0;

// Whether an early report may go out now, sleptMs after the last round.
bool mayReportEarly(uint32_t sleptMs) {
  // If nobody hears it, try less and less often, to spare the battery.
  if (sleptMs < (failuresInARow < 3 ? 5000UL : failuresInARow < 10 ? 60000UL : 600000UL)) return false;
  if (settings.link != kLorawan) return true;
  if (!lorawan.isActivated()) return sleptMs >= 600000UL;
  if (lorawan.timeUntilUplink() == 0) return true;
  while (earlyUplinks < MOST_EARLY_UPLINKS && millis() - earlyUplinkAt >= 3600000UL) {
    earlyUplinks++;
    earlyUplinkAt += 3600000UL;
  }
  if (earlyUplinks == 0 || sleptMs < 60000UL) return false;
  if (earlyUplinks == MOST_EARLY_UPLINKS) earlyUplinkAt = millis();
  earlyUplinks--;
  lorawan.setDutyCycle(false);  // runNode() puts it back
  return true;
}

// Sleeps, but wakes up when somebody opens the serial port, or when the product has something to
// tell. Returns true for that last one.
bool sleepFor(uint32_t ms) {
  const uint32_t start = millis();
  bool first = true;
  while (millis() - start < ms) {
    stillRunning();
    if (whileWaiting) whileWaiting(first);
    first = false;
    lookAfterUsb();
    if (Serial) setUpOverUsb();
    if (reportNow && reportNow() && mayReportEarly(millis() - start)) return true;
    const uint32_t left = ms - (millis() - start);
    delay(left < SLEEP_STEP_MS ? left : SLEEP_STEP_MS);
  }
  return false;
}

// ---------- The sensor's life ----------

void beginNode() {
  prepareSensor();
  const uint8_t leds[] = {LED_RED, LED_GREEN, LED_BLUE};
  for (const uint8_t led : leds) {
    pinMode(led, OUTPUT);
    digitalWrite(led, HIGH);  // off
  }
  pinMode(PIN_BATTERY_SENSE_ENABLE, OUTPUT);
  digitalWrite(PIN_BATTERY_SENSE_ENABLE, LOW);
  pinMode(PIN_CHARGE_STATUS, INPUT);
  analogReference(AR_INTERNAL_3_0);
  analogReadResolution(12);
  sleepFlashChip();
  randomSeed(NRF_FICR->DEVICEID[0] ^ NRF_FICR->DEVICEID[1]);

  Serial.begin(115200);
  InternalFS.begin();
  loadSettings(settings);
  loadHomeKey();
  sequence = sensorlink::firstSequence(countRestart());
  radioReady = startRadio();
  if (settings.link == kLorawan) startLorawan();
  // One blink for a working radio, five for a fault
  for (int i = 0; i < (radioReady ? 1 : 5); i++) {
    digitalWrite(radioReady ? LED_GREEN : LED_RED, LOW);
    delay(150);
    digitalWrite(radioReady ? LED_GREEN : LED_RED, HIGH);
    delay(150);
  }
}

uint32_t nextSequence() {
  sequence++;
  // After 65536 readings the lower half is used up and the count of restarts moves on.
  if ((sequence & 0xFFFF) == 0) sequence = sensorlink::firstSequence(countRestart());
  return sequence;
}

// One round: measure, report, sleep.
void runNode() {
  startNodeWatchdog();
  stillRunning();
  if (Serial) setUpOverUsb();
  const uint16_t batteryMv = readBatteryMv();
  static bool early = false;  // the product asked for this round
  if (batteryMv < BATTERY_STOP_MV && !early) {
    if (radioReady) radio.sleep();
    early = sleepFor(BATTERY_SAVE_PERIOD_S * 1000UL);
    return;
  }
  if (!radioReady) radioReady = startRadio();

  const float chipC = readCPUTemperature();
  sensorlink::Report report;
  report.nodeId = settings.nodeId;
  report.sequence = nextSequence();
  report.product = PRODUCT;
  report.batteryMv = batteryMv;
  measure(report, chipC);
  stillRunning();
  const bool batteryLow = batteryMv < BATTERY_SAVE_MV;
  if (digitalRead(PIN_CHARGE_STATUS) == LOW) report.flags |= sensorlink::kCharging;
  if (batteryLow) report.flags |= sensorlink::kBatteryLow;
  if (justRestarted) report.flags |= sensorlink::kRestarted;
  if (settings.hasAppKey) report.flags |= sensorlink::kLorawanReady;

  const bool viaLorawan = settings.link == kLorawan;
  const bool delivered = radioReady && (viaLorawan ? reportToGateway(report) : reportToReceiver(report));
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
  }

  if (reported) reported(delivered);

  if (radioReady && !whileWaiting) radio.sleep();
  uint32_t periodS = setting(sensorlink::kPeriodS);
  // Save the battery when it is low, and when the gateway has not let the sensor in for a while.
  const bool shutOut = viaLorawan && !lorawan.isActivated() && failuresInARow >= 6;
  if ((batteryLow || shutOut) && periodS < BATTERY_SAVE_PERIOD_S) periodS = BATTERY_SAVE_PERIOD_S;
  uint32_t waitMs = sensorlink::spreadMs(periodS, random(INT32_MAX));
  if (reportSoon) waitMs = 10000;
  reportSoon = false;
  if (viaLorawan) {
    lorawan.setDutyCycle(true, LORAWAN_AIRTIME_MS_PER_HOUR);
    const uint32_t allowedMs = lorawan.timeUntilUplink();
    if (allowedMs > waitMs) waitMs = allowedMs;
  }
  early = sleepFor(waitMs);
}
