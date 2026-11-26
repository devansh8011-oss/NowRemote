/*
  SimpleReceiver

  Prints whatever the SimpleSender board sends.
  The receiver does not need setMAC() - it accepts messages from any board.
*/

#include <NowRemote.h>

void setup() {
  Serial.begin(115200);
  NowRemote.begin();
}

void loop() {
  if (NowRemote.available()) {
    int number = NowRemote.receive();
    Serial.print("Received: ");
    Serial.println(number);
  }
}
