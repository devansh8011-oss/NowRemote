/*
  NowRemote - dead-simple ESP-NOW for ESP32 robots.
  https://github.com/devansh8011-oss/NowRemote
  MIT License - Copyright (c) 2026 Devansh
*/

#include "NowRemote.h"
#include <WiFi.h>
#include <esp_wifi.h>
#include <esp_timer.h>

NowRemoteClass NowRemote;

// ---------------------------------------------------------------------------
// Message format (inside one ESP-NOW packet):
//   'N' 'R' <version> <name length> <name bytes> <value bytes as text>
// ---------------------------------------------------------------------------
static const uint8_t MAGIC_1 = 'N';
static const uint8_t MAGIC_2 = 'R';
static const uint8_t PROTOCOL_VERSION = 1;
static const int HEADER_SIZE = 4;

struct Slot {
  char name[NOWREMOTE_MAX_NAME + 1];
  char value[NOWREMOTE_MAX_VALUE + 1];
  bool used;
};

static Slot slots[NOWREMOTE_MAX_KEYS];
static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
static volatile bool newData = false;
static volatile int64_t lastReceived = 0;  // microseconds

static void (*failsafeFunction)() = nullptr;
static uint32_t failsafeMs = 0;
static bool failsafeFired = false;
static esp_timer_handle_t failsafeTimer = nullptr;

static void say(const char* message) {
  Serial.print("[NowRemote] ");
  Serial.println(message);
}

// ---------------------------------------------------------------------------
// Start
// ---------------------------------------------------------------------------
bool NowRemoteClass::begin(uint8_t channel) {
  if (_started) return true;
  if (channel < 1 || channel > 13) {
    say("Channel must be between 1 and 13. Using channel 1.");
    channel = 1;
  }
  _channel = channel;

  if (WiFi.getMode() == WIFI_OFF) {
    WiFi.mode(WIFI_STA);
  }
  // If WiFi is not connected to a router, we choose the channel ourselves.
  if (WiFi.status() != WL_CONNECTED) {
    esp_wifi_set_channel(_channel, WIFI_SECOND_CHAN_NONE);
  }

  if (esp_now_init() != ESP_OK) {
    say("Could not start ESP-NOW. Try restarting the board.");
    return false;
  }
  esp_now_register_recv_cb(onReceive);

  lastReceived = esp_timer_get_time();
  _started = true;
  return true;
}

bool NowRemoteClass::ensureStarted() {
  if (_started) return true;
  return begin(_channel);
}

// ---------------------------------------------------------------------------
// MAC addresses
// ---------------------------------------------------------------------------
String NowRemoteClass::myMAC() {
  if (WiFi.getMode() == WIFI_OFF) WiFi.mode(WIFI_STA);
  uint8_t mac[6];
  esp_wifi_get_mac(WIFI_IF_STA, mac);
  char text[18];
  snprintf(text, sizeof(text), "%02X:%02X:%02X:%02X:%02X:%02X",
           mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
  Serial.print("[NowRemote] My MAC address is: ");
  Serial.println(text);
  return String(text);
}

bool NowRemoteClass::setMAC(const char* mac) {
  if (mac == nullptr) {
    say("setMAC() needs an address like \"24:6F:28:AA:BB:CC\".");
    return false;
  }
  unsigned int b[6];
  char extra;
  int found = sscanf(mac, "%x:%x:%x:%x:%x:%x%c", &b[0], &b[1], &b[2], &b[3], &b[4], &b[5], &extra);
  if (found != 6) {
    found = sscanf(mac, "%x-%x-%x-%x-%x-%x%c", &b[0], &b[1], &b[2], &b[3], &b[4], &b[5], &extra);
  }
  bool ok = (found == 6);
  for (int i = 0; ok && i < 6; i++) {
    if (b[i] > 0xFF) ok = false;
  }
  if (!ok) {
    Serial.print("[NowRemote] \"");
    Serial.print(mac);
    Serial.println("\" is not a valid MAC address. It should look like \"24:6F:28:AA:BB:CC\".");
    return false;
  }
  uint8_t bytes[6];
  for (int i = 0; i < 6; i++) bytes[i] = (uint8_t)b[i];
  return setMAC(bytes);
}

bool NowRemoteClass::setMAC(const uint8_t mac[6]) {
  if (!ensureStarted()) return false;

  if (_hasPeer && esp_now_is_peer_exist(_peer)) {
    esp_now_del_peer(_peer);
  }

  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, mac, 6);
  peer.channel = 0;  // 0 = use the current channel
  peer.ifidx = WIFI_IF_STA;
  peer.encrypt = false;

  if (!esp_now_is_peer_exist(mac) && esp_now_add_peer(&peer) != ESP_OK) {
    say("Could not add that MAC address. Check that it is correct.");
    _hasPeer = false;
    return false;
  }
  memcpy(_peer, mac, 6);
  _hasPeer = true;
  return true;
}

// ---------------------------------------------------------------------------
// Sending
// ---------------------------------------------------------------------------
String NowRemoteClass::numberText(double v) {
  char text[32];
  snprintf(text, sizeof(text), "%.6f", v);
  // Remove extra zeros: "3.500000" -> "3.5", "2.000000" -> "2"
  char* dot = strchr(text, '.');
  if (dot != nullptr) {
    char* end = text + strlen(text) - 1;
    while (end > dot && *end == '0') *end-- = '\0';
    if (end == dot) *end = '\0';
  }
  return String(text);
}

bool NowRemoteClass::sendText(const char* name, const String& text) {
  if (!ensureStarted()) return false;
  if (!_hasPeer) {
    say("No board to send to. Call NowRemote.setMAC(\"XX:XX:XX:XX:XX:XX\") in setup() first.");
    return false;
  }

  size_t nameLen = (name == nullptr) ? 0 : strlen(name);
  if (nameLen > NOWREMOTE_MAX_NAME) {
    say("Name is too long. Use 15 characters or fewer.");
    return false;
  }
  size_t valueLen = text.length();
  if (valueLen > NOWREMOTE_MAX_VALUE) {
    say("Message is too long. Use 200 characters or fewer.");
    return false;
  }

  uint8_t packet[HEADER_SIZE + NOWREMOTE_MAX_NAME + NOWREMOTE_MAX_VALUE];
  packet[0] = MAGIC_1;
  packet[1] = MAGIC_2;
  packet[2] = PROTOCOL_VERSION;
  packet[3] = (uint8_t)nameLen;
  memcpy(packet + HEADER_SIZE, name, nameLen);
  memcpy(packet + HEADER_SIZE + nameLen, text.c_str(), valueLen);

  esp_err_t result = esp_now_send(_peer, packet, HEADER_SIZE + nameLen + valueLen);
  return result == ESP_OK;
}

// ---------------------------------------------------------------------------
// Receiving (runs inside the WiFi task, so keep it short)
// ---------------------------------------------------------------------------
void NowRemoteClass::onReceive(const esp_now_recv_info_t* info, const uint8_t* data, int len) {
  (void)info;
  if (len < HEADER_SIZE || data[0] != MAGIC_1 || data[1] != MAGIC_2) return;
  if (data[2] != PROTOCOL_VERSION) return;

  int nameLen = data[3];
  if (nameLen > NOWREMOTE_MAX_NAME || HEADER_SIZE + nameLen > len) return;
  int valueLen = len - HEADER_SIZE - nameLen;
  if (valueLen > NOWREMOTE_MAX_VALUE) valueLen = NOWREMOTE_MAX_VALUE;

  char name[NOWREMOTE_MAX_NAME + 1];
  memcpy(name, data + HEADER_SIZE, nameLen);
  name[nameLen] = '\0';

  portENTER_CRITICAL(&lock);
  int target = -1;
  int freeSlot = -1;
  for (int i = 0; i < NOWREMOTE_MAX_KEYS; i++) {
    if (slots[i].used && strcmp(slots[i].name, name) == 0) { target = i; break; }
    if (!slots[i].used && freeSlot < 0) freeSlot = i;
  }
  if (target < 0) target = freeSlot;
  if (target >= 0) {
    Slot& s = slots[target];
    strcpy(s.name, name);
    memcpy(s.value, data + HEADER_SIZE + nameLen, valueLen);
    s.value[valueLen] = '\0';
    s.used = true;
  }
  newData = true;
  lastReceived = esp_timer_get_time();
  failsafeFired = false;
  portEXIT_CRITICAL(&lock);
}

bool NowRemoteClass::available() {
  return newData;
}

NowValue NowRemoteClass::receive() {
  return receive("");
}

NowValue NowRemoteClass::receive(const char* name) {
  if (name == nullptr) name = "";
  char copy[NOWREMOTE_MAX_VALUE + 1];
  bool found = false;

  portENTER_CRITICAL(&lock);
  for (int i = 0; i < NOWREMOTE_MAX_KEYS; i++) {
    if (slots[i].used && strcmp(slots[i].name, name) == 0) {
      strcpy(copy, slots[i].value);
      found = true;
      break;
    }
  }
  newData = false;
  portEXIT_CRITICAL(&lock);

  return found ? NowValue(copy) : NowValue();
}

// ---------------------------------------------------------------------------
// Failsafe
// ---------------------------------------------------------------------------
void NowRemoteClass::onTimer(void* arg) {
  (void)arg;
  if (failsafeFunction == nullptr || failsafeMs == 0) return;

  bool fire = false;
  portENTER_CRITICAL(&lock);
  int64_t silentMs = (esp_timer_get_time() - lastReceived) / 1000;
  if (!failsafeFired && silentMs >= (int64_t)failsafeMs) {
    failsafeFired = true;
    fire = true;
  }
  portEXIT_CRITICAL(&lock);

  if (fire) failsafeFunction();
}

void NowRemoteClass::failsafe(uint32_t ms, void (*function)()) {
  ensureStarted();
  if (ms == 0 || function == nullptr) {
    failsafeFunction = nullptr;
    failsafeMs = 0;
    return;
  }

  portENTER_CRITICAL(&lock);
  failsafeFunction = function;
  failsafeMs = ms;
  failsafeFired = false;
  lastReceived = esp_timer_get_time();
  portEXIT_CRITICAL(&lock);

  if (failsafeTimer == nullptr) {
    esp_timer_create_args_t args = {};
    args.callback = onTimer;
    args.name = "nowremote_failsafe";
    if (esp_timer_create(&args, &failsafeTimer) != ESP_OK) {
      say("Could not start the failsafe timer.");
      failsafeTimer = nullptr;
      return;
    }
    // Check the link every 20 ms.
    esp_timer_start_periodic(failsafeTimer, 20000);
  }
}
