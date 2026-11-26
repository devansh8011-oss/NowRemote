/*
  JoystickRemote

  A wireless remote for a robot car.
  Reads a 2-axis joystick and a button, and sends them to the robot
  50 times per second. Upload RobotCar to the robot.

  Wiring for a classic ESP32 DevKit (any analog joystick module):
    VRx -> GPIO 34
    VRy -> GPIO 35
    SW  -> GPIO 32 (other side to GND)
    +5V -> 3.3V,  GND -> GND
  On ESP32-S3 / C3 boards, use any analog-capable pins instead.
*/

#include <NowRemote.h>

const int JOY_X = 34;
const int JOY_Y = 35;
const int BUTTON = 32;

void setup() {
  Serial.begin(115200);
  pinMode(BUTTON, INPUT_PULLUP);

  NowRemote.begin();
  NowRemote.setMAC("24:6F:28:AA:BB:CC");   // <-- the ROBOT's MAC address
}

void loop() {
  // Joystick reads 0..4095. Turn it into -255..255 (0 = centre).
  int speed = map(analogRead(JOY_Y), 0, 4095, -255, 255);
  int turn  = map(analogRead(JOY_X), 0, 4095, -255, 255);
  int horn  = digitalRead(BUTTON) == LOW ? 1 : 0;

  NowRemote.send("speed", speed);
  NowRemote.send("turn", turn);
  NowRemote.send("horn", horn);

  delay(20);   // 50 times per second
}
