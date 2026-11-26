/*
  RobotCar

  A 2-wheel robot driven by JoystickRemote.
  If the remote is switched off or goes out of range, the failsafe
  stops the motors within half a second.

  Wiring for a classic ESP32 DevKit (L298N or any similar motor driver):
    Left motor:  ENA -> GPIO 25, IN1 -> GPIO 26, IN2 -> GPIO 27
    Right motor: ENB -> GPIO 14, IN3 -> GPIO 18, IN4 -> GPIO 19
    Buzzer (optional) -> GPIO 33
*/

#include <NowRemote.h>

const int ENA = 25, IN1 = 26, IN2 = 27;
const int ENB = 14, IN3 = 18, IN4 = 19;
const int BUZZER = 33;

void setMotor(int en, int inA, int inB, int power) {
  power = constrain(power, -255, 255);
  digitalWrite(inA, power > 0);
  digitalWrite(inB, power < 0);
  analogWrite(en, abs(power));
}

void stopMotors() {
  setMotor(ENA, IN1, IN2, 0);
  setMotor(ENB, IN3, IN4, 0);
  Serial.println("Signal lost - motors stopped");
}

void setup() {
  Serial.begin(115200);
  pinMode(IN1, OUTPUT); pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT); pinMode(IN4, OUTPUT);
  pinMode(BUZZER, OUTPUT);

  NowRemote.begin();
  NowRemote.failsafe(500, stopMotors);   // no signal for 500 ms -> stop
}

void loop() {
  if (NowRemote.available()) {
    int speed = NowRemote.receive("speed");
    int turn  = NowRemote.receive("turn");
    int horn  = NowRemote.receive("horn");

    setMotor(ENA, IN1, IN2, speed + turn);   // left wheel
    setMotor(ENB, IN3, IN4, speed - turn);   // right wheel
    digitalWrite(BUZZER, horn);
  }
}
