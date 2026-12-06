// Vest firmware (VL53L0X variant)

#include <Wire.h>
#include <VL53L0X.h>  // Pololu VL53L0X library
#include <Adafruit_DRV2605.h>  // Adafruit DRV2605 library

// Pin Config:
const uint8_t XSHUT_LEFT   = 4;
const uint8_t XSHUT_CENTER = 5;
const uint8_t XSHUT_RIGHT  = 6;
const uint8_t XSHUT_GROUND = 7;

const uint8_t ADDR_LEFT   = 0x30;
const uint8_t ADDR_CENTER = 0x31;
const uint8_t ADDR_RIGHT  = 0x32;
const uint8_t ADDR_GROUND = 0x33;

const uint8_t MOTOR_LEFT   = 15;
const uint8_t MOTOR_CENTER = 16;
const uint8_t MOTOR_RIGHT  = 17;

Adafruit_DRV2605 drv;
bool drvOk = false;

const int PWM_FREQ = 200;
const int PWM_RES  = 8;

VL53L0X sensorLeft, sensorCenter, sensorRight, sensorGround;

// Alert thresholds (mm) 
const int NEAR_MM = 600;
const int MID_MM  = 1200;
const int FAR_MM  = 2000;
const int STEP_DROP_MM = 400;

// misc smoothing 
float smLeft = FAR_MM, smCenter = FAR_MM, smRight = FAR_MM, smGround = 0;
const float EMA_ALPHA = 0.35;

void setup() {
  Serial.begin(115200);
  Wire.begin(8, 9); 
  Wire.setClock(400000);
  pinMode(XSHUT_LEFT, OUTPUT);
  pinMode(XSHUT_CENTER, OUTPUT);
  pinMode(XSHUT_RIGHT, OUTPUT);
  pinMode(XSHUT_GROUND, OUTPUT);
  digitalWrite(XSHUT_LEFT, LOW);
  digitalWrite(XSHUT_CENTER, LOW);
  digitalWrite(XSHUT_RIGHT, LOW);
  digitalWrite(XSHUT_GROUND, LOW);
  delay(10);

  initSensor(sensorLeft,   XSHUT_LEFT,   ADDR_LEFT);
  initSensor(sensorCenter, XSHUT_CENTER, ADDR_CENTER);
  initSensor(sensorRight,  XSHUT_RIGHT,  ADDR_RIGHT);
  initSensor(sensorGround, XSHUT_GROUND, ADDR_GROUND);

  VL53L0X* sensors[] = {&sensorLeft, &sensorCenter, &sensorRight, &sensorGround};
  for (VL53L0X* s : sensors) {

    s->setSignalRateLimit(0.1);
    s->setVcselPulsePeriod(VL53L0X::VcselPeriodPreRange, 18);
    s->setVcselPulsePeriod(VL53L0X::VcselPeriodFinalRange, 14);
    s->setMeasurementTimingBudget(200000); 
    s->startContinuous(50);
  }

  ledcAttach(MOTOR_LEFT,   PWM_FREQ, PWM_RES);
  ledcAttach(MOTOR_CENTER, PWM_FREQ, PWM_RES);
  ledcAttach(MOTOR_RIGHT,  PWM_FREQ, PWM_RES);

  // DRV2605L 
  if (drv.begin()) {
    drvOk = true;
    drv.selectLibrary(1);              
    drv.setMode(DRV2605_MODE_INTTRIG); 
    Serial.println("DRV2605L ready");
  } else {
    Serial.println("DRV2605L NOT found at 0x5A -- step alert disabled");
  }
}

void playStepAlert() {
  if (!drvOk) return;
  drv.setWaveform(0, 1);
  drv.setWaveform(1, 140);
  drv.setWaveform(2, 1);
  drv.setWaveform(3, 140);
  drv.setWaveform(4, 1);
  drv.setWaveform(5, 0); // end of seq
  drv.go();
}

void initSensor(VL53L0X &sensor, uint8_t xshutPin, uint8_t newAddr) {

  pinMode(xshutPin, INPUT);
  delay(10);
  sensor.setTimeout(500);
  sensor.setAddress(newAddr);
  if (!sensor.init()) {
    Serial.print("Failed to init sensor on XSHUT pin ");
    Serial.println(xshutPin);
  }
}

void loop() {
  smLeft   = smooth(smLeft,   readSensor(sensorLeft));
  smCenter = smooth(smCenter, readSensor(sensorCenter));
  smRight  = smooth(smRight,  readSensor(sensorRight));
  smGround = smooth(smGround, readSensor(sensorGround));

  driveZone(MOTOR_LEFT,   smLeft);
  driveZone(MOTOR_CENTER, smCenter);
  driveZone(MOTOR_RIGHT,  smRight);
  handleGroundSensor(smGround);

  static uint32_t lastPrint = 0;
  if (millis() - lastPrint > 200) {
    lastPrint = millis();
    Serial.printf("L:%4d  C:%4d  R:%4d  G:%4d\n",
                  (int)smLeft, (int)smCenter, (int)smRight, (int)smGround);
  }

  delay(20); 
}

int readSensor(VL53L0X &sensor) {
  int reading = sensor.readRangeContinuousMillimeters();
  if (sensor.timeoutOccurred()) return -1; // flagged 
  return reading;
}

float smooth(float prevValue, int rawReading) {
  if (rawReading <= 0) return prevValue; // ignore invalid/failed reads
  return EMA_ALPHA * rawReading + (1 - EMA_ALPHA) * prevValue;
}

void driveZone(uint8_t motorPin, float distanceMm) {
  int intensity = 0;
  int pulsePeriodMs = 0;

  if (distanceMm < NEAR_MM) {
    intensity = 255;
    pulsePeriodMs = 150;
  } else if (distanceMm < MID_MM) {
    float t = (MID_MM - distanceMm) / float(MID_MM - NEAR_MM);
    intensity = 90 + int(t * 120);
    pulsePeriodMs = 400;
  } else if (distanceMm < FAR_MM) {
    intensity = 60;
    pulsePeriodMs = 0;
  }

  if (intensity == 0) {
    ledcWrite(motorPin, 0);
    return;
  }

  if (pulsePeriodMs == 0) {
    ledcWrite(motorPin, intensity);
  } else {
    bool motorOn = (millis() % pulsePeriodMs) < (pulsePeriodMs / 2);
    ledcWrite(motorPin, motorOn ? intensity : 0);
  }
}

void handleGroundSensor(float distanceMm) {
  static float baseline = -1;
  if (baseline < 0) { baseline = distanceMm; return; }

  bool dropDetected = (distanceMm - baseline) > STEP_DROP_MM;

  static uint32_t lastAlert = 0;
  if (dropDetected) {
    // Cooldown 
    if (millis() - lastAlert > 1200) {
      playStepAlert();
      lastAlert = millis();
    }
  } else {
    baseline = smooth(baseline, distanceMm);
  }
}
