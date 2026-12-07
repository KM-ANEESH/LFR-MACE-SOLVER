#include <Arduino.h>

// Temporary Nano + TB6612FNG wiring test. Support the chassis with wheels clear.
// Serial Monitor at 115200: f = 10 s forward, g = full test, a/b = one wheel, x = stop.
// The optional momentary button from D2 to GND also starts the full test.
// Forward means the TOP of the tyre moves toward the sensor bar.
constexpr uint8_t STBY = 4, BUTTON = 2;
constexpr uint8_t PWMA = 5, AIN1 = 7, AIN2 = 8;   // Left
constexpr uint8_t PWMB = 6, BIN1 = 9, BIN2 = 10;  // Right
constexpr int SPEED_PWM = 120;
constexpr unsigned FORWARD_MS = 1800, TURN_MS = 350, PAUSE_MS = 600;
// U-turn is a double-length right pivot. Actual angles depend on the floor and speed.
static_assert(FORWARD_MS + 4 * TURN_MS + 3 * PAUSE_MS == 5000, "Check test timing");

void stopMotors() {
  digitalWrite(STBY, LOW);
  analogWrite(PWMA, 0);
  analogWrite(PWMB, 0);
}

bool runStep(int left, int right, unsigned duration) {
  // Configure both channels while in standby. Positive is forward in Robot.cpp.
  stopMotors();
  digitalWrite(AIN1, left > 0);
  digitalWrite(AIN2, left < 0);
  digitalWrite(BIN1, right > 0);
  digitalWrite(BIN2, right < 0);
  analogWrite(PWMA, left ? SPEED_PWM : 0);
  analogWrite(PWMB, right ? SPEED_PWM : 0);
  if (left || right) digitalWrite(STBY, HIGH);
  const unsigned long start = millis();
  while (millis() - start < duration) {
    if (Serial.available() && Serial.read() == 'x') {
      stopMotors();
      Serial.println(F("Stopped."));
      return false;
    }
  }
  stopMotors();
  return true;
}

void fullTest() {
  Serial.println(F("1. Forward: both forward"));
  if (!runStep(1, 1, FORWARD_MS) || !runStep(0, 0, PAUSE_MS)) return;
  Serial.println(F("2. Right: left forward, right backward"));
  if (!runStep(1, -1, TURN_MS) || !runStep(0, 0, PAUSE_MS)) return;
  Serial.println(F("3. Left: left backward, right forward"));
  if (!runStep(-1, 1, TURN_MS) || !runStep(0, 0, PAUSE_MS)) return;
  Serial.println(F("4. U-turn: longer right pivot"));
  if (runStep(1, -1, 2 * TURN_MS)) Serial.println(F("Done. Motors off."));
}

void setup() {
  pinMode(STBY, OUTPUT);
  digitalWrite(STBY, LOW);
  pinMode(PWMA, OUTPUT);
  pinMode(PWMB, OUTPUT);
  pinMode(AIN1, OUTPUT);
  pinMode(AIN2, OUTPUT);
  pinMode(BIN1, OUTPUT);
  pinMode(BIN2, OUTPUT);
  stopMotors();
  pinMode(BUTTON, INPUT_PULLUP);
  Serial.begin(115200);
  Serial.println(F("Wheels lifted? f = 10 s forward, g = 5 s test, a = left, b = right, x = stop"));
}

void loop() {
  // Require a fresh press. A held button cannot trigger repeated runs.
  static bool armed = false;
  if (digitalRead(BUTTON) == HIGH) {
    if (!armed) {
      delay(25);
      armed = digitalRead(BUTTON) == HIGH;
    }
  } else if (armed) {
    delay(25);
    if (digitalRead(BUTTON) == LOW) {
      armed = false;
      fullTest();
      return;
    }
  }
  if (!Serial.available()) return;
  switch (Serial.read()) {
    case 'f':
      Serial.println(F("Both wheels forward for 10 s. Send x to stop."));
      if (runStep(1, 1, 10000)) Serial.println(F("Done. Motors off."));
      break;
    case 'g': fullTest(); break;
    case 'a':
      Serial.println(F("A: left wheel forward only, 1.5 s"));
      runStep(1, 0, 1500);
      break;
    case 'b':
      Serial.println(F("B: right wheel forward only, 1.5 s"));
      runStep(0, 1, 1500);
      break;
  }
}
