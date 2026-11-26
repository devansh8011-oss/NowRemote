/*
  SimpleSender

  Sends a counting number to another ESP32 once per second.
  Upload SimpleReceiver to the other board.

  Replace the MAC address below with the one FindMyMAC printed
  on the receiving board.
*/

#include <NowRemote.h>

int count = 0;

void setup() {
  Serial.begin(115200);
  NowRemote.begin();
  NowRemote.setMAC("24:6F:28:AA:BB:CC");   // <-- the RECEIVER's MAC address
}

void loop() {
  NowRemote.send(count);
  Serial.print("Sent: ");
  Serial.println(count);

  count++;
  delay(1000);
}
