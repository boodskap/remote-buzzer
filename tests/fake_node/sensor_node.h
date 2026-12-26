// Stands in for the shared sensor_node.h: settings, a battery, a file, and a receiver that answers.
#pragma once
#include "Arduino.h"
#include "RadioLib.h"
#include "config.h"
#include "sensor_link.h"

#define LOG(...) do { if (false) printf(__VA_ARGS__); } while (0)
constexpr uint8_t PIN_LORA_IRQ = D1;
enum Link : uint8_t { kHomeReceiver = 0, kLorawan = 1 };
struct Settings {
  uint8_t link = 0, onTrial = 0, hasAppKey = 0;
  uint16_t nodeId = 0xB0B0;
  sensorlink::Items<sensorlink::kMaxSettings> product;
};
extern Settings settings;
extern SX1262 radio;
extern LoRaWANNode lorawan;
extern bool radioReady, justRestarted, describeNext, reportSoon;
extern uint16_t failuresInARow, silentUplinks;

void prepareSensor();
void measure(sensorlink::Report&, float);

extern uint16_t fakeBatteryMv;
extern bool fakeAnswers;             // whether the receiver is there
extern int fakeRestarts;
extern sensorlink::Report fakeTold;  // what the buzzer sent last
extern int fakeTimesTold;
extern std::string fakeFile, fakeKnown;
inline std::string& fakeNamed(const char* name) { return strcmp(name, "/known") ? fakeFile : fakeKnown; }

inline int32_t setting(uint8_t code) { return settings.product.get(code, 0); }
inline uint16_t readBatteryMv() { return fakeBatteryMv; }
inline bool saveSettings(const Settings&) { return true; }
inline bool readFile(const char* name, void* data, size_t size) { const std::string& f = fakeNamed(name); if (f.size() != size) return false; memcpy(data, f.data(), size); return true; }
inline bool writeFile(const char* name, const void* data, size_t size) { fakeNamed(name).assign(static_cast<const char*>(data), size); return true; }
inline void restart() { fakeRestarts++; }
inline void switchLink(Link link, bool) { settings.link = link; fakeRestarts++; }
inline uint32_t nextSequence() { static uint32_t n = 0; return ++n; }
inline bool startRadio() { return true; }
inline void takeSettings(const sensorlink::Items<sensorlink::kMaxSettings>& wanted) {
  for (size_t i = 0; i < wanted.count; i++) settings.product.change(wanted.list[i].code, wanted.list[i].value);
  if (wanted.count) reportSoon = true;
}
inline bool reportToReceiver(const sensorlink::Report& r) { fakeTold = r; fakeTimesTold++; radio.listening = false; return fakeAnswers; }
inline bool joinLorawan() { return lorawan.in = fakeAnswers; }
inline bool reportToGateway(const sensorlink::Report& r) { fakeTold = r; fakeTimesTold++; return true; }
inline void showSettings() {}
extern uint8_t fakeKey[16];
extern bool fakeHasKey;
inline const uint8_t* linkKey() { return fakeHasKey ? fakeKey : LINK_KEY; }
inline bool obey(char* line) {
  if (!strcmp(line, "key none")) return fakeHasKey = false, true;
  if (!strncmp(line, "key ", 4)) return fakeHasKey = sensorlink::parseHex(line + 4, fakeKey, sizeof(fakeKey));
  return !strcmp(line, "show") || !strcmp(line, "help");
}
inline void beginNode() { prepareSensor(); for (const sensorlink::Item& item : PRODUCT_SETTINGS) settings.product.add(item.code, item.value); radioReady = true; }
