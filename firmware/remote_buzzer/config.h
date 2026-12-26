// Settings built into the remote buzzer. The parts marked SAME must match the receiver's config.h.
// The same program goes on every sensor: what differs from unit to unit (the link, the LoRaWAN
// keys and so on) is set over USB or by radio, and kept on the sensor.
#pragma once
#include <Arduino.h>
#include <stdint.h>

#include "sensor_link.h"

// SAME: the key that every sensor starts with. It is public, so anybody could pose as your sensor with it.
// You need not change it here: give each sensor the key of your home over USB, which the receiver shows
// under "Add a sensor" on its page. For many units it can be quicker to put your own 16 numbers here.
constexpr uint8_t LINK_KEY[16] = {0x31, 0x9C, 0x47, 0xE0, 0x5B, 0x12, 0xAA, 0x6D,
                                  0x84, 0x3F, 0xC1, 0x70, 0x2E, 0xD9, 0x56, 0x0B};
// SAME: radio settings for the home receiver, inside India's licence-exempt 865-868 MHz band.
constexpr uint32_t LORA_HZ = 865402500;
constexpr uint32_t LORA_BANDWIDTH_HZ = 125000;
constexpr uint8_t LORA_SPREADING = 9;
constexpr uint8_t LORA_CODING = 7;
constexpr uint8_t LORA_SYNC = 0x12;
constexpr uint16_t LORA_PREAMBLE = 12;

constexpr uint32_t ANSWER_WAIT_MS = 1200;  // how long to listen for the receiver's answer

constexpr int8_t POWER_START_DBM = 14;
constexpr int8_t POWER_MIN_DBM = 2;
constexpr int8_t POWER_MAX_DBM = 20;

// LoRaWAN region: IN865, EU868, US915, AU915, AS923, AS923_2, AS923_3, AS923_4, KR920 or CN470.
// US915 and AU915 usually need sub-band 2, CN470 sub-band 1, the others 0.
#define LORAWAN_REGION IN865
constexpr uint8_t LORAWAN_SUB_BAND = 0;
constexpr uint8_t LORAWAN_PORT = 1;
// The Things Network allows 30 s of sending a day, which is 1250 ms an hour.
constexpr uint32_t LORAWAN_AIRTIME_MS_PER_HOUR = 1250;

// What this product is, and its settings with their first values. They can be changed on the
// receiver's web page, from the LoRaWAN gateway and over USB. Codes are in sensor_link.h. Which
// sensors it sounds for is chosen over USB or with the button, and kept separately.
constexpr sensorlink::ProductCode PRODUCT = sensorlink::kBuzzerProduct;
constexpr const char* PRODUCT_NAME = "Buzzer";
static const sensorlink::Item PRODUCT_SETTINGS[] = {
    {sensorlink::kPeriodS, 600},  // tell the receiver every 10 minutes that it is alive
    {sensorlink::kBuzzer, 1},     // 0: only the siren sounds, for example at night
    {sensorlink::kSwitchOn, 0},   // 1: ring now, until the button is pressed
};
constexpr uint8_t FIRST_VOLUME = 8;  // 1 to 10. The siren is always at 10

// Battery limits for a 3.7 V lithium cell. They only count while the charger gives no power.
constexpr uint16_t BATTERY_SAVE_MV = 3550;  // below this, beep now and then
constexpr uint16_t BATTERY_STOP_MV = 3300;  // below this, stop listening until there is power
constexpr uint16_t BATTERY_SAVE_PERIOD_S = 3600;
