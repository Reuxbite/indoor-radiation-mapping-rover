#include <Arduino.h>
#include <WiFi.h>
#include <WiFiUdp.h>

// ---------- WI-FI ----------
#include "secrets.h"  // Define WIFI_NAME and WIFI_PASSWORD locally.
const uint16_t UDP_PORT = 4210;

WiFiUDP udp;
IPAddress laptopIP;
uint16_t laptopPort = 0;
bool laptopKnown = false;

// ---------- PINS ----------
const uint8_t ENA = 25;
const uint8_t IN1 = 32;
const uint8_t IN2 = 33;
const uint8_t IN3 = 16;
const uint8_t IN4 = 17;
const uint8_t ENB = 18;
const uint8_t GEIGER_PIN = 27;

// ---------- SETTINGS ----------
const uint8_t MOTOR_SPEED = 110;
const uint32_t MOTOR_TIMEOUT_MS = 1200;
const uint32_t SETTLE_TIME_MS = 2000;
const uint32_t REPORT_INTERVAL_MS = 1000;
const uint32_t STATUS_INTERVAL_MS = 500;

volatile uint32_t geigerPulses = 0;
volatile bool geigerEnabled = false;

bool motorsRunning = false;
uint32_t lastMotorCommandMs = 0;
uint32_t motorsStoppedMs = 0;
uint32_t countingStartedMs = 0;
uint32_t lastReportMs = 0;
uint32_t lastStatusMs = 0;
uint32_t previousPulseCount = 0;
uint32_t latestPulsesPerSecond = 0;
uint32_t latestCPM = 0;

// ---------- GEIGER ----------
void IRAM_ATTR geigerInterrupt() {
  if (geigerEnabled) geigerPulses++;
}

void disableGeiger() {
  noInterrupts();
  geigerEnabled = false;
  geigerPulses = 0;
  interrupts();

  previousPulseCount = 0;
  latestPulsesPerSecond = 0;
  latestCPM = 0;
}

void startGeiger(uint32_t now) {
  noInterrupts();
  geigerPulses = 0;
  geigerEnabled = true;
  interrupts();

  countingStartedMs = now;
  lastReportMs = now;
  previousPulseCount = 0;
  Serial.println("GEIGER COUNTING STARTED");
}

// ---------- MOTORS ----------
void setMotor(uint8_t pin1, uint8_t pin2, uint8_t enablePin, int speedValue) {
  speedValue = constrain(speedValue, -255, 255);

  if (speedValue > 0) {
    digitalWrite(pin1, HIGH);
    digitalWrite(pin2, LOW);
    analogWrite(enablePin, speedValue);
  } else if (speedValue < 0) {
    digitalWrite(pin1, LOW);
    digitalWrite(pin2, HIGH);
    analogWrite(enablePin, -speedValue);
  } else {
    analogWrite(enablePin, 0);
    digitalWrite(pin1, LOW);
    digitalWrite(pin2, LOW);
  }
}

void stopMotors() {
  setMotor(IN1, IN2, ENA, 0);
  setMotor(IN3, IN4, ENB, 0);
  motorsRunning = false;
  motorsStoppedMs = millis();
  disableGeiger();
  Serial.println("STOPPED");
}

void moveRover(int leftSpeed, int rightSpeed, const char* message) {
  disableGeiger();
  setMotor(IN1, IN2, ENA, leftSpeed);
  setMotor(IN3, IN4, ENB, rightSpeed);
  motorsRunning = true;
  lastMotorCommandMs = millis();
  Serial.println(message);
}

void runCommand(char command) {
  switch (tolower(command)) {
    case 'w': moveRover(MOTOR_SPEED, MOTOR_SPEED, "FORWARD"); break;
    case 's': moveRover(-MOTOR_SPEED, -MOTOR_SPEED, "BACKWARD"); break;
    case 'a': moveRover(-MOTOR_SPEED, MOTOR_SPEED, "LEFT"); break;
    case 'd': moveRover(MOTOR_SPEED, -MOTOR_SPEED, "RIGHT"); break;
    case 'x': stopMotors(); break;
    default: stopMotors(); break;
  }
}

// ---------- WI-FI COMMANDS ----------
void readWiFiCommand() {
  int packetSize = udp.parsePacket();

  while (packetSize > 0) {
    char command;

    if (udp.read(&command, 1) == 1) {
      laptopIP = udp.remoteIP();
      laptopPort = udp.remotePort();
      laptopKnown = true;
      runCommand(command);
    }

    packetSize = udp.parsePacket();
  }
}

const char* roverState(uint32_t now) {
  if (motorsRunning) return "MOVING";
  if (geigerEnabled) return "COUNTING";
  if (now - motorsStoppedMs < SETTLE_TIME_MS) return "SETTLING";
  return "STARTING";
}

void sendStatus(uint32_t now) {
  if (!laptopKnown) return;

  uint32_t pulses;
  noInterrupts();
  pulses = geigerPulses;
  interrupts();

  char message[140];
  snprintf(
    message,
    sizeof(message),
    "{\"state\":\"%s\",\"pps\":%lu,\"total\":%lu,\"cpm\":%lu}",
    roverState(now),
    (unsigned long)latestPulsesPerSecond,
    (unsigned long)pulses,
    (unsigned long)latestCPM
  );

  udp.beginPacket(laptopIP, laptopPort);
  udp.print(message);
  udp.endPacket();
}

// ---------- MOVE -> STOP -> SETTLE -> COUNT ----------
void updateGeiger(uint32_t now) {
  if (motorsRunning) return;

  if (!geigerEnabled) {
    if (now - motorsStoppedMs >= SETTLE_TIME_MS) startGeiger(now);
    return;
  }

  if (now - lastReportMs >= REPORT_INTERVAL_MS) {
    uint32_t pulses;
    noInterrupts();
    pulses = geigerPulses;
    interrupts();

    latestPulsesPerSecond = pulses - previousPulseCount;
    uint32_t elapsedMs = now - countingStartedMs;
    latestCPM = elapsedMs > 0 ? (pulses * 60000UL) / elapsedMs : 0;

    Serial.print("Pulses/s: ");
    Serial.print(latestPulsesPerSecond);
    Serial.print(" | Total: ");
    Serial.print(pulses);
    Serial.print(" | CPM: ");
    Serial.println(latestCPM);

    previousPulseCount = pulses;
    lastReportMs = now;
  }
}

void setup() {
  Serial.begin(115200);

  pinMode(ENA, OUTPUT);
  pinMode(IN1, OUTPUT);
  pinMode(IN2, OUTPUT);
  pinMode(IN3, OUTPUT);
  pinMode(IN4, OUTPUT);
  pinMode(ENB, OUTPUT);
  pinMode(GEIGER_PIN, INPUT_PULLUP);

  attachInterrupt(digitalPinToInterrupt(GEIGER_PIN), geigerInterrupt, FALLING);
  stopMotors();

  WiFi.mode(WIFI_STA);
  WiFi.setSleep(false);
  WiFi.begin(WIFI_NAME, WIFI_PASSWORD);

  Serial.print("Connecting to hotspot");
  while (WiFi.status() != WL_CONNECTED) {
    delay(500);
    Serial.print(".");
  }

  udp.begin(UDP_PORT);

  Serial.println();
  Serial.println("WI-FI CONNECTED");
  Serial.print("ESP32 IP: ");
  Serial.println(WiFi.localIP());
}

void loop() {
  uint32_t now = millis();

  readWiFiCommand();

  if (motorsRunning && now - lastMotorCommandMs >= MOTOR_TIMEOUT_MS) {
    Serial.println("AUTO STOP");
    stopMotors();
  }

  updateGeiger(now);

  if (now - lastStatusMs >= STATUS_INTERVAL_MS) {
    lastStatusMs = now;
    sendStatus(now);
  }
}