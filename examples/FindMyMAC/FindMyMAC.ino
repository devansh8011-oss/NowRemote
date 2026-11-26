/*
  FindMyMAC

  Step 1 of every NowRemote project.
  Upload this to the board that will RECEIVE (for example, your robot),
  open Serial Monitor at 115200, and copy the MAC address it prints.
  You will paste it into setMAC() on the sending board.
*/

#include <NowRemote.h>

void setup() {
  Serial.begin(115200);
  delay(1000);
  NowRemote.begin();
  NowRemote.myMAC();   // prints something like: 24:6F:28:AA:BB:CC
}

void loop() {
}
