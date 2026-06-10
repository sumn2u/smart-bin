#include <Servo.h>
#include <LiquidCrystal.h>

// LCD pins: RS, E, D4, D5, D6, D7
LiquidCrystal lcd(12, 11, 5, 4, 3, 2);

// Servos
Servo servo1;  // Rotating platform
Servo servo2;  // Drop gate
const int SERVO1_PIN = 6;
const int SERVO2_PIN = 7;

// Ultrasonic pins
const int TRIG_PIN = 9;
const int ECHO_PIN = 8;

// LED pin
const int LED_PIN = 10;

// Trash labels
const char* labels[] = {
  "Glass", "Metal", "Paper", "Organic", "Cloth", "Soft Plastic", "Hard Plastic"
};

// Servo1 angles for bins
const int servo1Angles[] = {0, 26, 51, 77, 103, 129, 154};

// Ultrasonic state
unsigned long lastCheck = 0;
bool objectDetected = false;
unsigned long detectionStart = 0;
unsigned long lostStart = 0;
bool locked = false;  // NEW: lock until object leaves

// Last detected class
int pendingClassId = 0;  // always updated from Python
int lockedClassId = 0;   // frozen until object leaves

// Input buffer
char inputBuffer[10];
byte index = 0;

void setup() {
  Serial.begin(9600);
  lcd.begin(16, 2);
  lcd.print("Waiting...");

  pinMode(TRIG_PIN, OUTPUT);
  pinMode(ECHO_PIN, INPUT);
  pinMode(LED_PIN, OUTPUT);

  servo1.attach(SERVO1_PIN);
  servo2.attach(SERVO2_PIN);

  servo1.write(0);  // start at 0°
  servo2.write(0);  // gate closed
  digitalWrite(LED_PIN, LOW);
}

long readDistanceCM() {
  digitalWrite(TRIG_PIN, LOW);
  delayMicroseconds(2);
  digitalWrite(TRIG_PIN, HIGH);
  delayMicroseconds(10);
  digitalWrite(TRIG_PIN, LOW);
  long duration = pulseIn(ECHO_PIN, HIGH, 30000); // 30 ms timeout
  if (duration == 0) return 999; // no reading
  return duration * 0.034 / 2;
}

// Smooth servo movement
void smoothMove(Servo &servo, int targetAngle, int stepDelay = 15) {
  int current = servo.read();
  if (targetAngle > current) {
    for (int pos = current; pos <= targetAngle; pos++) {
      servo.write(pos);
      delay(stepDelay);
    }
  } else {
    for (int pos = current; pos >= targetAngle; pos--) {
      servo.write(pos);
      delay(stepDelay);
    }
  }
}

void loop() {
  // --- Receive class ID from Python ---
  while (Serial.available() > 0) {
    char received = Serial.read();
    if (received == '\n') {
      inputBuffer[index] = '\0';
      int classId = atoi(inputBuffer);
      index = 0;

      if (classId >= 1 && classId <= 7) {
        pendingClassId = classId;  // always update pending
      }
    } else {
      if (index < sizeof(inputBuffer) - 1) {
        inputBuffer[index++] = received;
      }
    }
  }

  // --- Ultrasonic check every 200 ms ---
  if (millis() - lastCheck >= 200) {
    lastCheck = millis();
    long distance = readDistanceCM();

    if (distance <= 20) {
      digitalWrite(LED_PIN, HIGH);

      if (!objectDetected) {
        objectDetected = true;
        detectionStart = millis();  // mark detection start
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Detecting...");
      }

      // After 1s confirm detection
      if (!locked && millis() - detectionStart >= 1000 && pendingClassId > 0) {
        locked = true;                 // freeze destination
        lockedClassId = pendingClassId;

        // Show LCD
        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Destination:");
        lcd.setCursor(0, 1);
        lcd.print(labels[lockedClassId - 1]);

        // Move to bin + open gate
        smoothMove(servo1, servo1Angles[lockedClassId - 1]);
        servo2.write(40);
      }

    } else {
      digitalWrite(LED_PIN, LOW);

      if (objectDetected) {
        objectDetected = false;
        lostStart = millis();  // mark time object disappeared
      }

      // After 0.5s of no object → reset system
      if (!objectDetected && locked && millis() - lostStart >= 500) {
        servo2.write(0);          // close gate
        smoothMove(servo1, 0);    // return to 0° slowly

        lcd.clear();
        lcd.setCursor(0, 0);
        lcd.print("Waiting...");

        locked = false;           // unlock for next round
        lockedClassId = 0;
      }
    }
  }
}
