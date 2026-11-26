# NowRemote

**Dead-simple ESP-NOW for ESP32 robots.** Send and receive values between two ESP32 boards in one line, just like `Serial`. No WiFi router needed.

```cpp
NowRemote.send("speed", 120);              // on the remote
int speed = NowRemote.receive("speed");    // on the robot
```

ESP-NOW is fast, low-latency, and works without a router, which makes it great for robot remotes. But the official API means callbacks, peer structs, `memcpy`, and matching `struct`s on both boards. NowRemote hides all of that behind **8 functions** and adds a **one-line failsafe** that stops your robot when the signal is lost.

![Compile examples](https://github.com/devansh8011-oss/NowRemote/actions/workflows/compile.yml/badge.svg)

---

## Features

- **Serial-style API:** `send()`, `available()`, `receive()`
- **Send numbers or text** (`int`, `float`, `String`, `"text"`), with or without a name
- **Named values** let you send many controls (`"speed"`, `"turn"`, `"horn"`) and read each one on the other side
- **Failsafe:** `NowRemote.failsafe(500, stopMotors);` runs your code if the remote goes quiet
- **Plain-English error messages** in Serial Monitor (`"[NowRemote] No board to send to. Call NowRemote.setMAC(...) first."`)
- Your code never runs inside the WiFi callback, so `Serial.print()` and `delay()` in `loop()` are safe
- Works on **ESP32, ESP32-S2, S3, C3, C6** and other ESP32 boards

## Requirements

- An ESP32 board (any variant)
- **ESP32 board package 3.0 or newer** (Tools > Board > Boards Manager > "esp32 by Espressif Systems")

## Installation

**Arduino IDE:** Sketch > Include Library > Manage Libraries… > search **NowRemote** > Install.

**Manual:** download this repo as a ZIP, then Sketch > Include Library > Add .ZIP Library…

---

## Quick start (3 steps)

### 1. Find the receiver's MAC address

Upload this to the board that will **receive** (your robot) and open Serial Monitor at 115200:

```cpp
#include <NowRemote.h>

void setup() {
  Serial.begin(115200);
  NowRemote.begin();
  NowRemote.myMAC();   // prints: [NowRemote] My MAC address is: 24:6F:28:AA:BB:CC
}

void loop() {}
```

Copy the address it prints.

### 2. Sender (the remote)

```cpp
#include <NowRemote.h>

void setup() {
  NowRemote.begin();
  NowRemote.setMAC("24:6F:28:AA:BB:CC");   // the RECEIVER's MAC from step 1
}

void loop() {
  NowRemote.send("speed", analogRead(34));
  NowRemote.send("turn",  analogRead(35));
  delay(20);
}
```

### 3. Receiver (the robot)

```cpp
#include <NowRemote.h>

void stopMotors() {
  // turn your motors off here
}

void setup() {
  Serial.begin(115200);
  NowRemote.begin();
  NowRemote.failsafe(500, stopMotors);   // no signal for 500 ms -> stop
}

void loop() {
  if (NowRemote.available()) {
    int speed = NowRemote.receive("speed");
    int turn  = NowRemote.receive("turn");
    Serial.print(speed);
    Serial.print("  ");
    Serial.println(turn);
  }
}
```

The receiver doesn't need `setMAC()`. It accepts messages from any NowRemote board. Only the board that **sends** needs to know the other board's MAC address. For two-way communication, call `setMAC()` on both boards, each with the other board's address.

---

## All functions

| Function | What it does |
|---|---|
| `NowRemote.begin()` | Starts ESP-NOW. Call once in `setup()`. |
| `NowRemote.myMAC()` | Prints this board's MAC address to Serial and returns it as a `String`. |
| `NowRemote.setMAC("24:6F:28:AA:BB:CC")` | Sets the board you send to. `-` separators also work. |
| `NowRemote.send(value)` | Sends a number or text. |
| `NowRemote.send("name", value)` | Sends a value with a name. |
| `NowRemote.available()` | `true` when something new has arrived since your last `receive()`. |
| `NowRemote.receive()` | The last value sent with `send(value)`. |
| `NowRemote.receive("name")` | The last value sent with that name. Gives `0` / empty text if nothing has arrived yet. |
| `NowRemote.failsafe(ms, function)` | Runs `function` once if nothing arrives for `ms` milliseconds. It runs again if the signal comes back and is lost again. |

### Sending different kinds of values

```cpp
NowRemote.send(42);                 // whole number
NowRemote.send(3.75);               // decimal
NowRemote.send("hello");            // text
NowRemote.send("mode", "auto");     // named text
NowRemote.send("battery", 7.4);     // named decimal
```

### Using a received value

`receive()` gives you a value you can treat as a number **or** as text:

```cpp
int   speed = NowRemote.receive("speed");
float volts = NowRemote.receive("battery");
String mode = NowRemote.receive("mode");

Serial.println(NowRemote.receive("mode"));

if (NowRemote.receive("mode") == "auto")  { ... }
if (NowRemote.receive("speed") > 100)     { ... }
```

### Limits

- Names: up to **15 characters**
- Values: up to **200 characters**
- A receiver remembers up to **16 different names**

---

## Examples

Find them in File > Examples > NowRemote.

| Example | What it shows |
|---|---|
| **FindMyMAC** | Prints the board's MAC address (step 1 of every project) |
| **SimpleSender** / **SimpleReceiver** | Send a counter from one board to another |
| **JoystickRemote** / **RobotCar** | Wireless robot car with a joystick remote and failsafe |

---

## Troubleshooting

**Nothing is received**
- Check that the MAC in `setMAC()` is the **receiver's** address (from FindMyMAC), not the sender's.
- Both boards must call `NowRemote.begin()`.
- If one board is also connected to a WiFi router, it moves to the router's channel. Use `NowRemote.begin(6)` on the other board if the router is on channel 6. (Both boards use channel 1 by default.)

**`#error "NowRemote needs the ESP32 board package version 3.0 or newer"`**
Update the ESP32 board package in Boards Manager.

**`#error "NowRemote only works on ESP32 boards"`**
Select an ESP32 board in Tools > Board.

**The failsafe fires right after the robot starts**
That's on purpose. Until the first message arrives, the robot treats the link as lost and keeps the motors stopped.

---

## How it works (for the curious)

Each `send()` becomes one ESP-NOW packet with a tiny header (`NR` + version + name length), the name, and the value as text. The receiver keeps the **latest value for each name**. For robot controls that's exactly what you want: a stale joystick reading is never applied late. The failsafe is checked every 20 ms by a background timer, so it works even if your `loop()` is busy.

## License

MIT © 2026 Devansh. See [LICENSE](LICENSE).
