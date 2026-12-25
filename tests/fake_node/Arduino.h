// Just enough of Arduino to run the sketch on a computer. Time passes only in delay().
#pragma once
#include <math.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <string>

enum { LOW, HIGH, INPUT, OUTPUT, INPUT_PULLUP, D0 = 0, D1 = 1, D6 = 6, D7 = 7, PIN_CHARGING_CURRENT = 22, PIN_CHARGE_STATUS = 23 };
extern uint32_t fakeMs;
extern int fakePins[32];
inline uint32_t millis() { return fakeMs; }
inline void delay(uint32_t ms) { fakeMs += ms; }
inline void pinMode(uint8_t, uint8_t) {}
inline void digitalWrite(uint8_t pin, uint8_t level) { fakePins[pin] = level; }
inline int digitalRead(uint8_t pin) { return fakePins[pin]; }
inline long random(long) { return 0; }

#define taskENTER_CRITICAL() do {} while (0)
#define taskEXIT_CRITICAL() do {} while (0)
enum { TASK_PRIO_NORMAL = 2 };
struct FakeScheduler { void startLoop(void (*)(), uint32_t, uint32_t, const char*) {} };
extern FakeScheduler Scheduler;

enum { PWM_PRESCALER_PRESCALER_DIV_8 = 3 };
struct FakePwm {
  uint32_t top = 0, on = 0;
  void setClockDiv(int) {}
  void setMaxValue(uint32_t t) { top = t; }
  void addPin(int) {}
  void removePin(int) {}
  void begin() {}
  void stop() { on = 0; }
  void writePin(int, uint32_t value, bool) { on = value; }
};
extern FakePwm HwPWM2;

struct FakePower { uint32_t USBREGSTATUS; };
extern FakePower fakePower;
#define NRF_POWER (&fakePower)
#define POWER_USBREGSTATUS_VBUSDETECT_Msk 1UL
struct FakeWatchdog { uint32_t CONFIG, CRV, RREN, TASKS_START, RR[8]; };
extern FakeWatchdog fakeWatchdog;
#define NRF_WDT (&fakeWatchdog)
enum { WDT_CONFIG_SLEEP_Run = 1, WDT_CONFIG_SLEEP_Pos = 0, WDT_RREN_RR0_Msk = 1, WDT_RR_RR_Reload = 0x6E524635 };

struct FakeSerial {
  bool open = false;
  std::string in, out;
  operator bool() const { return open; }
  bool available() const { return !in.empty(); }
  char read() { const char c = in[0]; in.erase(0, 1); return c; }
  void println(const char* text) { out += text; out += '\n'; }
  void printf(const char* format, ...) {
    char text[200];
    va_list all;
    va_start(all, format);
    vsnprintf(text, sizeof(text), format, all);
    va_end(all);
    out += text;
  }
};
extern FakeSerial Serial;
