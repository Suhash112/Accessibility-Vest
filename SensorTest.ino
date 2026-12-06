// Vest sensor test
// Board: ESP32-S3 Dev Module. Library: "VL53L0X" by Pololu (Library Manager).
// Wire only one sensor for this test

#include <Wire.h>
#include <VL53L0X.h>

const int SDA_PIN = 8;
const int SCL_PIN = 9;

const int MOTOR_TEST_PIN = 15;

VL53L0X sensor;

void scanI2C() {
  Serial.println("I2C scan:");
  int found = 0;
  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) {
      Serial.print("  device at 0x");
      Serial.println(addr, HEX);
      found++;
    }
  }
  if (found == 0) Serial.println("  nothing found -- check SDA/SCL/VIN/GND wiring");
  Serial.println("  expected: 0x29 (VL53L0X), 0x5A (DRV2605L, if connected)");
}

void setup() {
  Serial.begin(115200);

  delay(3000); 
  
  Serial.println("--- Sketch is bypassing wait loop and running now! ---");
  
  Wire.begin(SDA_PIN, SCL_PIN);
  Wire.setClock(400000);

  scanI2C();

  sensor.setTimeout(500);
  if (!sensor.init()) {
    Serial.println("Sensor init FAILED -- see the scan results above");
    while (true) delay(1000);
  }
  sensor.startContinuous(100);

  if (MOTOR_TEST_PIN >= 0) {
    ledcAttach(MOTOR_TEST_PIN, 200, 8);
  }
  
  Serial.println("Sensor OK. Move your hand in front of it.");
}



void loop() {
  int mm = sensor.readRangeContinuousMillimeters();
  if (sensor.timeoutOccurred()) {
    Serial.println("timeout");
  } else {
    Serial.print(mm);
    Serial.println(" mm");
    if (MOTOR_TEST_PIN >= 0) {
      int duty = (mm < 600) ? 255 : (mm < 1200) ? 120 : 0;
      ledcWrite(MOTOR_TEST_PIN, duty);
    }
  }
  delay(100);
}

