/*
  NowRemote - dead-simple ESP-NOW for ESP32 robots.

  Send and receive numbers or text between two ESP32 boards with one line,
  using the other board's MAC address. Includes an optional failsafe that
  runs your code (for example, stopping the motors) when the signal is lost.

  https://github.com/devansh8011-oss/NowRemote
  MIT License - Copyright (c) 2026 Devansh
*/

#ifndef NOWREMOTE_H
#define NOWREMOTE_H

#if !defined(ARDUINO_ARCH_ESP32)
#error "NowRemote only works on ESP32 boards. Select an ESP32 board in Tools > Board."
#endif

#include <Arduino.h>
#include <esp_arduino_version.h>
#include <esp_now.h>

#if ESP_ARDUINO_VERSION_MAJOR < 3
#error "NowRemote needs the ESP32 board package version 3.0 or newer. Update it in Tools > Board > Boards Manager."
#endif

// Longest name you can use with send("name", value).
#define NOWREMOTE_MAX_NAME 15
// Longest value (number or text) you can send in one message.
#define NOWREMOTE_MAX_VALUE 200
// How many different names a receiver can remember at once.
#define NOWREMOTE_MAX_KEYS 16

/*
  A received value. Use it like a number or like text:

    int speed   = NowRemote.receive("speed");
    float temp  = NowRemote.receive("temp");
    String word = NowRemote.receive("cmd");
    Serial.println(NowRemote.receive());
    if (NowRemote.receive("cmd") == "stop") { ... }
*/
class NowValue : public String {
public:
  NowValue() : String() {}
  NowValue(const char* text) : String(text) {}

  // Read the value as a number. Text that is not a number reads as 0.
  operator double() const { return toDouble(); }

  // Compare with text: value == "stop"
  using String::operator==;
  using String::operator!=;

  // Compare with numbers: value == 0, value != 5, value == 2.5
  bool operator==(int n) const { return toDouble() == n; }
  bool operator!=(int n) const { return toDouble() != n; }
  bool operator==(long n) const { return toDouble() == n; }
  bool operator!=(long n) const { return toDouble() != n; }
  bool operator==(double n) const { return toDouble() == n; }
  bool operator!=(double n) const { return toDouble() != n; }
};

class NowRemoteClass {
public:
  // Start ESP-NOW. Call once in setup(). Both boards must use the same channel (default 1).
  bool begin(uint8_t channel = 1);

  // Print this board's MAC address to Serial (and return it as text).
  String myMAC();

  // Set the MAC address of the board you want to send to, e.g. "24:6F:28:AA:BB:CC".
  bool setMAC(const char* mac);
  bool setMAC(const String& mac) { return setMAC(mac.c_str()); }
  bool setMAC(const uint8_t mac[6]);

  // Send a number or text: send(120), send(3.5), send("hello")
  template <typename T>
  bool send(const T& value) { return sendText("", toText(value)); }

  // Send a named value: send("speed", 120)
  template <typename T>
  bool send(const char* name, const T& value) { return sendText(name, toText(value)); }

  // True when something new has arrived since you last called receive().
  bool available();

  // The last value sent with send(value).
  NowValue receive();

  // The last value sent with send("name", value). Returns 0 / empty if nothing arrived yet.
  NowValue receive(const char* name);

  // Run your function once if nothing arrives for `ms` milliseconds,
  // e.g. failsafe(500, stopMotors). It can fire again after the signal returns and is lost again.
  void failsafe(uint32_t ms, void (*function)());

private:
  bool sendText(const char* name, const String& text);
  bool ensureStarted();

  static String toText(const String& v) { return v; }
  static String toText(const char* v) { return String(v); }
  static String toText(char v) { return String(v); }
  static String toText(bool v) { return v ? String("1") : String("0"); }
  static String toText(float v) { return numberText(v); }
  static String toText(double v) { return numberText(v); }
  template <typename T>
  static String toText(const T& v) { return String(v); }
  static String numberText(double v);

  static void onReceive(const esp_now_recv_info_t* info, const uint8_t* data, int len);
  static void onTimer(void* arg);

  bool _started = false;
  bool _hasPeer = false;
  uint8_t _peer[6] = {0};
  uint8_t _channel = 1;
};

extern NowRemoteClass NowRemote;

#endif
