// A radio that hands over one packet from the test.
#pragma once
#include "Arduino.h"

enum { RADIOLIB_ERR_NONE = 0, RADIOLIB_ERR_CRC_MISMATCH = -7, RADIOLIB_LORAWAN_MAX_PAYLOAD_SIZE = 242, RADIOLIB_LORAWAN_CLASS_C = 2 };
struct SX1262 {
  uint8_t data[160];
  size_t size = 0;
  bool damaged = false, listening = false;
  int startReceive() { fakePins[D1] = LOW; listening = true; return RADIOLIB_ERR_NONE; }
  size_t getPacketLength() const { return size; }
  int readData(uint8_t* out, size_t n) { memcpy(out, data, n); return damaged ? RADIOLIB_ERR_CRC_MISMATCH : RADIOLIB_ERR_NONE; }
  void setRxBoostedGainMode(bool) {}
  float getSNR() const { return 6; }
  float getRSSI() const { return -90; }
  void sleep() { listening = false; }
};
struct LoRaWANNode {
  bool in = false;
  int cls = 0;
  uint8_t down[8];
  size_t size = 0;
  bool isActivated() const { return in; }
  void setClass(int c) { cls = c; }
  int getDownlinkClassC(uint8_t* out, size_t* n) { if (!size) return 0; memcpy(out, down, size); *n = size; size = 0; return 3; }
  uint32_t timeUntilUplink() const { return 0; }
};
