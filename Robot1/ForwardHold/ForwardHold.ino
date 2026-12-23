#include <Arduino.h>
#include <Wire.h>
#include <MPU6050_light.h>

// Mega 2560, MPU6050 at 0x68. Point forward before power-up.
// Starts automatically after calibration. No serial commands.
MPU6050 mpu(Wire);
const byte pins[4][2] = {
  {4,5},   // front right
  {3,2},   // back right
  {11,10}, // back left
  {9,8}    // front left
};
const int BASE_PWM = 135;
const int MAX_TRIM = 95;
const float KP = 4.5f;   // PWM per degree
const float KD = 0.35f;  // damp quick turns
const int CORRECTION_SIGN = -1; // same mounting as final.ino
float target;
unsigned long started;

void drive(int right, int left) {
  for (byte i=0; i<4; i++) {
    analogWrite(pins[i][1], 0);
    analogWrite(pins[i][0], constrain((i<2 ? right : left),0,230));
  }
}

void faultStop() {
  drive(0,0);
  for (;;) delay(100);
}

void checkMPU() {
  Wire.beginTransmission(0x68);
  if (Wire.endTransmission()!=0 || Wire.getWireTimeoutFlag()) faultStop();
}

void setup() {
  for (byte i=0; i<4; i++) {
    pinMode(pins[i][0],OUTPUT);
    pinMode(pins[i][1],OUTPUT);
  }
  drive(0,0);
  Wire.begin();
  Wire.setClock(100000);
  Wire.setWireTimeout(15000UL,true);
  delay(1500);
  if (mpu.begin()!=0) faultStop();
  delay(500);
  mpu.calcGyroOffsets(); // keep robot stationary
  checkMPU();
  mpu.update();
  unsigned long settling=millis();
  while (millis()-settling<1000UL) {
    mpu.update();
    delay(4);
  }
  checkMPU();
  target=mpu.getAngleZ(); // captured once, never changed by a push
  started=millis();
}

void loop() {
  checkMPU();
  mpu.update();
  if (Wire.getWireTimeoutFlag()) faultStop();
  float error=target-mpu.getAngleZ();
  while (error>180.0f) error-=360.0f;
  while (error< -180.0f) error+=360.0f;
  float rate=mpu.getGyroZ();
  float trim=CORRECTION_SIGN*(KP*error-KD*rate);
  if (fabs(error)<0.7f && fabs(rate)<2.0f) trim=0;
  trim=constrain(trim,-MAX_TRIM,MAX_TRIM);
  unsigned long elapsed=millis()-started;
  int speed=elapsed<600UL ? (BASE_PWM*elapsed)/600UL : BASE_PWM;
  int change=constrain((int)trim,-speed,speed);
  drive(speed-change,speed+change);
  delay(3);
}

