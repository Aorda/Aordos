// First test for the GIGA: blinks the blue light, one second on, one second off.
// Blue, because green pulsing means upload mode and red flashing means a crash.
// It also reports over USB, so the PC can check that the program runs.

void setup() {
  Serial.begin(115200);
  pinMode(LEDB, OUTPUT);
}

void loop() {
  static uint32_t count = 0;
  digitalWrite(LEDB, LOW);   // the GIGA's lights are on when the pin is LOW
  Serial.print("Aordos blink ");
  Serial.println(++count);
  delay(1000);
  digitalWrite(LEDB, HIGH);
  delay(1000);
}
