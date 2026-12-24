#include <Arduino.h>
#include <Wire.h>
#include <MPU6050_light.h>
#include <EEPROM.h>
#include <util/crc16.h>
#include <math.h>

// ==========================================
// ROBOCUP NATIONALS - SOCCER ATTACKER
// ARDUINO MEGA 2560
// ==========================================

struct GreenRecord;

// ==========================================
// MOTOR PINS
// ==========================================

#define FR_IN1 8
#define FR_IN2 10

#define BR_IN1 11
#define BR_IN2 12

#define BL_IN1 6
#define BL_IN2 7

#define FL_IN1 4
#define FL_IN2 5

const int FR_FORWARD = 1;
const int BR_FORWARD = 1;
const int BL_FORWARD = 1;
const int FL_FORWARD = 1;

const bool ENABLE_MOTORS = true;

// ==========================================
// SPEED SETTINGS
// ==========================================

const int MAX_SPEED = 230;
const int ESCAPE_SPEED = 210;
const int SEARCH_SPEED = 120;

const int WEAK_PWM = 200;
const int MEDIUM_PWM = 175;
const int ALIGN_PWM = 150;
const int PUSH_PWM = 230;

// ==========================================
// MPU6050
// ==========================================

MPU6050 mpu(Wire);

float targetHeading = 0;

const float HEADING_KP = 4.5f;
const float HEADING_KD = 0.35f;
const float HEADING_DEADBAND = 0.7f;

const int MAX_CORRECTION = 95;
const int CORRECTION_SIGN = 1;

// ==========================================
// IR PHOTODIODES
// ==========================================

const byte irPins[6] = {
  A0, A1, A2, A3, A4, A5
};

const int IR_THRESHOLD = 30;
const int IR_MEDIUM = 75;
const int IR_STRONG = 160;

const bool PULSED_IR = true;
const bool IR_RISES = true;

int background[6] = {};
int strength[6] = {};

int ballDirection = 0;
int rawPeak = 0;
int filteredPeak = 0;
int attackPWM = 0;

// ==========================================
// TCA9548A AND APDS9960
// ==========================================

#define TCA_ADDR 0x70
#define APDS_ADDR 0x39

#define FRONT 0
#define BACK  1
#define LEFT  2
#define RIGHT 3

const byte CHANNELS[4] = {
  3,  // FRONT
  0,  // BACK
  2,  // LEFT
  1   // RIGHT
};

const char* SENSOR_NAMES[4] = {
  "FRONT",
  "BACK",
  "LEFT",
  "RIGHT"
};

// ==========================================
// APDS9960 REGISTERS
// ==========================================

#define APDS_ENABLE  0x80
#define APDS_ATIME   0x81
#define APDS_CONTROL 0x8F
#define APDS_ID      0x92
#define APDS_STATUS  0x93

#define APDS_CDATAL  0x94
#define APDS_RDATAL  0x96
#define APDS_GDATAL  0x98
#define APDS_BDATAL  0x9A

// ==========================================
// GREEN CALIBRATION
// ==========================================

const int GREEN_MARGIN = 60;

int minRG[4], maxRG[4];
int minBG[4], maxBG[4];

struct ColorData {
  uint16_t clear;
  uint16_t red;
  uint16_t green;
  uint16_t blue;

  int rgRatio;
  int bgRatio;

  bool white;
  bool valid;
};

ColorData color[4];

bool sensorReady[4] = {};

unsigned long colorUpdated[4] = {};

byte nextColorSensor = 0;

// ==========================================
// TIMING SETTINGS
// ==========================================

const unsigned long COLOR_INTERVAL = 5;
const unsigned long COLOR_FRESH_MS = 100;

const unsigned long ESCAPE_TIME = 250;
const unsigned long RECOVERY_MS = 400;

const unsigned long DEBUG_INTERVAL = 250;
const unsigned long START_DELAY = 3000;

const unsigned long SAMPLE_GAP_MS = 32;

unsigned long lastColorRead = 0;
unsigned long lastDebug = 0;

// ==========================================
// BOUNDARY ESCAPE VARIABLES
// ==========================================

const byte FRONT_BIT = 1 << FRONT;
const byte BACK_BIT = 1 << BACK;
const byte LEFT_BIT = 1 << LEFT;
const byte RIGHT_BIT = 1 << RIGHT;

byte escapeMask = 0;
byte blockedMask = 0;
byte freshMask = 0;
byte greenRounds = 0;

unsigned long lastVote[4] = {};
unsigned long clearSince = 0;
unsigned long recoveryStart = 0;

bool escapeActive = false;

// ==========================================
// ROBOT CONTROL
// ==========================================

bool robotEnabled = false;
bool greenReady = false;
bool sampling = false;
bool starting = false;
bool autoCheck = false;

unsigned long commandTime = 0;
unsigned long sampleTime = 0;

unsigned long checkStarted = 0;
unsigned long checkStamp[4] = {};

byte counts[4] = {};
byte checkRounds = 0;
byte checkMask = 0;

// ==========================================
// BALL SEARCH VARIABLES
// ==========================================

const unsigned long SEARCH_WAIT_MS = 300;
const unsigned long SEARCH_BACK_MS = 500;
const unsigned long STEP_BACK_MS = 300;

const unsigned long SEARCH_RADII_MS[] = {
  600, 900, 1200
};

const byte SEARCH_LEVELS = 3;

bool searching = false;
bool lastSideRight = false;
bool skipBackup = false;

unsigned long lostAt = 0;

int candidate = 0;

byte votes = 0;
byte strongVotes = 0;
byte misses = 0;

// ==========================================
// EEPROM STORAGE
// ==========================================

const byte GREEN_VALID = 0xA5;
const byte GREEN_VERSION = 1;

const int SLOT_SIZE = 64;

struct GreenRecord {
  uint32_t sequence;
  int16_t bounds[4][4];
  uint16_t margin;
  byte version;
  byte sensorChannels[4];
  uint16_t checksum;
};

int activeSlot = -1;
uint32_t savedSequence = 0;

// ==========================================
// MOTOR CONTROL
// ==========================================

void motor(int pin1, int pin2, int speedVal) {

  speedVal = constrain(speedVal, -255, 255);

  if (!ENABLE_MOTORS) {
    speedVal = 0;
  }

  if (speedVal > 0) {

    analogWrite(pin2, 0);
    analogWrite(pin1, speedVal);
  }

  else if (speedVal < 0) {

    analogWrite(pin1, 0);
    analogWrite(pin2, -speedVal);
  }

  else {

    analogWrite(pin1, 0);
    analogWrite(pin2, 0);
  }
}

void setMotors(int fr, int br, int bl, int fl) {

  motor(FR_IN1, FR_IN2, fr * FR_FORWARD);
  motor(BR_IN1, BR_IN2, br * BR_FORWARD);
  motor(BL_IN1, BL_IN2, bl * BL_FORWARD);
  motor(FL_IN1, FL_IN2, fl * FL_FORWARD);
}

void stopMotors() {

  setMotors(0, 0, 0, 0);
}

// ==========================================
// MPU6050 PD HEADING CORRECTION
// ==========================================

float normalizeAngle(float angle) {

  while (angle > 180) angle -= 360;
  while (angle < -180) angle += 360;

  return angle;
}

int getCorrection() {

  float error = normalizeAngle(
    targetHeading - mpu.getAngleZ()
  );

  float rate = mpu.getGyroZ();

  if (fabs(error) < HEADING_DEADBAND &&
      fabs(rate) < 2.0f) {

    return 0;
  }

  int correction = (int)(
    CORRECTION_SIGN *
    (HEADING_KP * error - HEADING_KD * rate)
  );

  return constrain(
    correction,
    -MAX_CORRECTION,
    MAX_CORRECTION
  );
}

// ==========================================
// OMNI WHEEL MOVEMENT
// ==========================================

void moveRobot(int forwardSpeed, int strafeSpeed) {

  // Prevent immediate movement back
  // towards a recently detected boundary.

  if (!escapeActive && blockedMask) {

    if (millis() - recoveryStart >= RECOVERY_MS) {
      blockedMask = 0;
    }

    if ((forwardSpeed > 0 &&
         (blockedMask & FRONT_BIT)) ||
        (forwardSpeed < 0 &&
         (blockedMask & BACK_BIT))) {

      forwardSpeed = 0;
    }

    if ((strafeSpeed > 0 &&
         (blockedMask & RIGHT_BIT)) ||
        (strafeSpeed < 0 &&
         (blockedMask & LEFT_BIT))) {

      strafeSpeed = 0;
    }

    if (!forwardSpeed && !strafeSpeed) {
      stopMotors();
      return;
    }
  }

  int correction = getCorrection();

  int fr = forwardSpeed - strafeSpeed - correction;
  int br = forwardSpeed + strafeSpeed - correction;
  int bl = forwardSpeed + strafeSpeed + correction;
  int fl = forwardSpeed - strafeSpeed + correction;

  int peak = max(
    max(abs(fr), abs(br)),
    max(abs(bl), abs(fl))
  );

  if (peak > MAX_SPEED) {

    fr = (long)fr * MAX_SPEED / peak;
    br = (long)br * MAX_SPEED / peak;
    bl = (long)bl * MAX_SPEED / peak;
    fl = (long)fl * MAX_SPEED / peak;
  }

  setMotors(fr, br, bl, fl);
}

void forward(int speedVal) {
  moveRobot(speedVal, 0);
}

void backward(int speedVal) {
  moveRobot(-speedVal, 0);
}

void strafeLeft(int speedVal) {
  moveRobot(0, -speedVal);
}

void strafeRight(int speedVal) {
  moveRobot(0, speedVal);
}

// ==========================================
// TCA9548A CHANNEL SELECTION
// ==========================================

bool selectChannel(byte channel) {

  Wire.beginTransmission(TCA_ADDR);
  Wire.write((byte)0);

  if (Wire.endTransmission() != 0) {
    return false;
  }

  Wire.beginTransmission(TCA_ADDR);
  Wire.write((byte)(1 << channel));

  return Wire.endTransmission() == 0;
}

// ==========================================
// APDS9960 REGISTER FUNCTIONS
// ==========================================

bool writeAPDS(byte reg, byte value) {

  Wire.beginTransmission(APDS_ADDR);

  Wire.write(reg);
  Wire.write(value);

  return Wire.endTransmission() == 0;
}

int readAPDS(byte reg) {

  Wire.beginTransmission(APDS_ADDR);
  Wire.write(reg);

  if (Wire.endTransmission(false) != 0) {
    return -1;
  }

  if (Wire.requestFrom(
      (uint8_t)APDS_ADDR,
      (uint8_t)1) != 1) {

    return -1;
  }

  return Wire.read();
}

bool read16(byte reg, uint16_t &value) {

  Wire.beginTransmission(APDS_ADDR);
  Wire.write(reg);

  if (Wire.endTransmission(false) != 0) {
    return false;
  }

  if (Wire.requestFrom(
      (uint8_t)APDS_ADDR,
      (uint8_t)2) != 2) {

    return false;
  }

  uint16_t lowByteValue = Wire.read();
  uint16_t highByteValue = Wire.read();

  value = lowByteValue | (highByteValue << 8);

  return true;
}

// ==========================================
// UPDATED APDS9960 INITIALIZATION
// SUPPORTS 0xA8 SENSOR ID
// ==========================================

bool initAPDS(byte index) {

  if (!selectChannel(CHANNELS[index])) {

    Serial.print(SENSOR_NAMES[index]);
    Serial.println(F(" TCA ERROR"));

    return false;
  }

  delay(10);

  int id = readAPDS(APDS_ID);

  Serial.print(SENSOR_NAMES[index]);
  Serial.print(F(" CH"));
  Serial.print(CHANNELS[index]);
  Serial.print(F(" ID: "));

  if (id < 0) {

    Serial.println(F("READ FAILED"));
    return false;
  }

  Serial.print(F("0x"));
  Serial.println(id, HEX);

  // UPDATED SENSOR ID CHECK

  if (id != 0x9E &&
      id != 0xAB &&
      id != 0xA8 &&
      id != 0x9C) {

    Serial.print(SENSOR_NAMES[index]);
    Serial.println(F(" ID ERROR"));

    return false;
  }

  bool ok = true;

  ok &= writeAPDS(APDS_ENABLE, 0x00);

  delay(10);

  // Approximately 27.8 ms integration

  ok &= writeAPDS(APDS_ATIME, 0xF6);

  // 16x gain

  ok &= writeAPDS(APDS_CONTROL, 0x02);

  // Power and colour sensing enabled

  ok &= writeAPDS(APDS_ENABLE, 0x03);

  delay(50);

  return ok;
}

// ==========================================
// GREEN-ONLY FIELD DETECTION
// ==========================================

bool detectWhite(
  byte index,
  uint16_t r,
  uint16_t g,
  uint16_t b,
  int &rg,
  int &bg
) {

  if (g == 0) {

    rg = 0;
    bg = 0;

    return true;
  }

  rg = min(32767L, (long)r * 1000L / g);
  bg = min(32767L, (long)b * 1000L / g);

  // Anything outside calibrated green
  // is treated as a white boundary.

  return (
    g <= r ||
    g <= b ||
    rg < minRG[index] ||
    rg > maxRG[index] ||
    bg < minBG[index] ||
    bg > maxBG[index]
  );
}

// ==========================================
// READ COLOUR SENSOR
// ==========================================

bool readColor(byte index) {

  if (!selectChannel(CHANNELS[index])) {
    return false;
  }

  int status = readAPDS(APDS_STATUS);

  if (status < 0) return false;

  if (!(status & 0x01)) return false;

  uint16_t c, r, g, b;

  bool ok =
    read16(APDS_CDATAL, c) &&
    read16(APDS_RDATAL, r) &&
    read16(APDS_GDATAL, g) &&
    read16(APDS_BDATAL, b);

  if (!ok) return false;

  int rg, bg;

  bool white = detectWhite(
    index, r, g, b, rg, bg
  );

  color[index].clear = c;
  color[index].red = r;
  color[index].green = g;
  color[index].blue = b;

  color[index].rgRatio = rg;
  color[index].bgRatio = bg;

  color[index].white = white;
  color[index].valid = true;

  colorUpdated[index] = millis();

  if (escapeActive &&
      !white &&
      !(freshMask & (1 << index)) &&
      colorUpdated[index] - lastVote[index]
      >= SAMPLE_GAP_MS) {

    lastVote[index] = colorUpdated[index];

    freshMask |= 1 << index;
  }

  return true;
}

// ==========================================
// UPDATE COLOUR SENSORS
// ==========================================

void updateColorSensors() {

  unsigned long now = millis();

  if (now - lastColorRead < COLOR_INTERVAL) {
    return;
  }

  lastColorRead = now;

  byte index = nextColorSensor;

  if (sensorReady[index]) {
    readColor(index);
  }

  nextColorSensor =
    (nextColorSensor + 1) % 4;
}

bool colorsHealthy() {

  unsigned long now = millis();

  for (byte i = 0; i < 4; i++) {

    if (!sensorReady[i]) return false;

    if (!color[i].valid) return false;

    if (now - colorUpdated[i] > COLOR_FRESH_MS) {
      return false;
    }
  }

  return true;
}

bool initializeColorReadings() {

  for (byte i = 0; i < 4; i++) {

    bool success = false;

    for (byte attempt = 0;
         attempt < 20;
         attempt++) {

      if (readColor(i)) {

        success = true;
        break;
      }

      delay(10);
    }

    if (!success) {

      Serial.print(F("COLOR READ FAILED: "));
      Serial.println(SENSOR_NAMES[i]);

      return false;
    }
  }

  return true;
}

// ==========================================
// IR CALIBRATION
// ==========================================

void calibrateIR() {

  Serial.println(
    F("Keep ball OFF for IR calibration")
  );

  delay(1000);

  for (byte n = 0; n < 32; n++) {

    for (byte i = 0; i < 6; i++) {

      background[i] += analogRead(irPins[i]);
    }

    mpu.update();
  }

  for (byte i = 0; i < 6; i++) {

    background[i] /= 32;
  }

  Serial.println(F("IR CALIBRATION DONE"));
}

// ==========================================
// BALL DIRECTION DETECTION
// ==========================================

int readBallDirection() {

  int peak = 0;
  int best = 0;

  for (byte i = 0; i < 6; i++) {

    analogRead(irPins[i]);

    int low = 1023;
    int high = 0;
    int sum = 0;

    for (byte n = 0; n < 10; n++) {

      int v = analogRead(irPins[i]);

      low = min(low, v);
      high = max(high, v);

      sum += v;
    }

    int delta = sum / 10 - background[i];

    strength[i] = PULSED_IR
                  ? high - low
                  : max(0, (IR_RISES ? delta : -delta));

    if (strength[i] > peak) {

      peak = strength[i];
      best = i;
    }
  }

  rawPeak = peak;

  if (peak < IR_THRESHOLD) {
    return 0;
  }

  int total = 0;
  long weighted = 0;

  for (int i = 0; i < 6; i++) {

    if (abs(i - best) > 1 ||
        strength[i] < IR_THRESHOLD) {

      continue;
    }

    total += strength[i];

    weighted += (2 * i - 5) *
                (long)strength[i];
  }

  if (abs(weighted) * 2 <= total) return 5;

  if (weighted <= -4L * total) return 1;

  if (weighted >= 4L * total) return 9;

  return weighted < 0 ? 3 : 7;
}

// ==========================================
// BALL CONFIDENCE FILTERING
// ==========================================

void resetTracking() {

  candidate = 0;
  ballDirection = 0;
  filteredPeak = 0;
  rawPeak = 0;
  attackPWM = 0;

  votes = 0;
  strongVotes = 0;
  misses = 0;

  searching = false;
}

int confirmBall(int raw, int peak) {

  if (!raw) {

    candidate = 0;
    votes = 0;
    strongVotes = 0;

    if (misses < 2) misses++;

    if (misses >= 2) filteredPeak = 0;

    return 0;
  }

  bool resume =
    misses == 1 &&
    filteredPeak > 0 &&
    raw == ballDirection;

  misses = 0;

  if (candidate != raw) {

    candidate = raw;
    votes = 0;
    strongVotes = 0;
  }

  if (votes < 3) votes++;

  if (peak < IR_STRONG) {

    strongVotes = 0;
  }

  else if (strongVotes < 2) {

    strongVotes++;
  }

  if (ballDirection && filteredPeak) {

    if (raw != ballDirection && votes < 2) {
      return ballDirection;
    }
  }

  else if (!resume &&
           votes < 3 &&
           strongVotes < 2) {

    return 0;
  }

  filteredPeak = filteredPeak
                 ? (3L * filteredPeak + peak + 2) / 4
                 : peak;

  return raw;
}

// ==========================================
// INTELLIGENT ATTACK SPEED
// ==========================================

int chooseAttackPWM(int direction, int peak) {

  if (peak < IR_MEDIUM) {
    return WEAK_PWM;
  }

  if (peak < IR_STRONG) {
    return MEDIUM_PWM;
  }

  if (direction == 5) {
    return PUSH_PWM;
  }

  return ALIGN_PWM;
}

// ==========================================
// EXPANDING BALL SEARCH
// ==========================================

void searchForBall() {

  unsigned long now = millis();

  if (!searching) {

    searching = true;
    lostAt = now;
  }

  unsigned long t = now - lostAt;

  // Initial waiting period

  if (t < SEARCH_WAIT_MS) {

    stopMotors();
    return;
  }

  t -= SEARCH_WAIT_MS;

  for (byte i = 0; i < SEARCH_LEVELS; i++) {

    // Backward search

    if (!skipBackup) {

      unsigned long backTime =
        i == 0 ? SEARCH_BACK_MS : STEP_BACK_MS;

      if (t < backTime) {

        backward(SEARCH_SPEED);
        return;
      }

      t -= backTime;
    }

    unsigned long radius = SEARCH_RADII_MS[i];

    // Repeat widest sideways search only

    if (i == SEARCH_LEVELS - 1) {

      t %= 4 * radius;
    }

    if (t < 4 * radius) {

      bool firstSide =
        (t < radius || t >= 3 * radius);

      if (firstSide == lastSideRight) {

        strafeRight(SEARCH_SPEED);
      }

      else {

        strafeLeft(SEARCH_SPEED);
      }

      return;
    }

    t -= 4 * radius;
  }
}

// ==========================================
// ATTACKER LOGIC
// ==========================================

void attackerLogic(int direction) {

  attackPWM = 0;

  if (direction == 0) {

    searchForBall();
    return;
  }

  searching = false;
  skipBackup = false;

  if (direction != 5) {

    lastSideRight = direction > 5;
  }

  attackPWM = chooseAttackPWM(
    direction,
    filteredPeak
  );

  int side = attackPWM / 2;

  switch (direction) {

    case 1:
      strafeLeft(attackPWM);
      break;

    case 3:
      moveRobot(attackPWM - side, -side);
      break;

    case 5:
      forward(attackPWM);
      break;

    case 7:
      moveRobot(attackPWM - side, side);
      break;

    case 9:
      strafeRight(attackPWM);
      break;

    default:
      stopMotors();
      break;
  }
}

// ==========================================
// BOUNDARY ESCAPE
// ==========================================

bool contradictory(byte mask) {

  return (
    ((mask & FRONT_BIT) && (mask & BACK_BIT)) ||
    ((mask & LEFT_BIT) && (mask & RIGHT_BIT))
  );
}

void resetConfirmation() {

  greenRounds = 0;
  freshMask = 0;

  for (byte i = 0; i < 4; i++) {

    lastVote[i] = colorUpdated[i];
  }
}

bool avoidBoundary() {

  byte seen = 0;

  for (byte i = 0; i < 4; i++) {

    if (color[i].white) {

      seen |= 1 << i;
    }
  }

  unsigned long now = millis();

  if (seen) {

    escapeActive = true;

    resetConfirmation();

    // Do not reverse escape direction
    // if contradictory boundaries appear.

    if (contradictory(seen | escapeMask)) {

      stopMotors();
      return true;
    }

    // Remember original escape direction

    escapeMask |= seen;
  }

  else {

    if (!escapeActive) {
      return false;
    }

    // Require three fresh green rounds

    if (greenRounds < 3 && freshMask == 15) {

      freshMask = 0;

      if (++greenRounds == 3) {

        clearSince = now;
      }
    }

    // Extra inward movement

    if (greenRounds == 3 &&
        now - clearSince >= ESCAPE_TIME) {

      blockedMask = escapeMask;

      recoveryStart = now;

      escapeActive = false;
      escapeMask = 0;

      return false;
    }
  }

  if (!escapeMask) {

    stopMotors();
    return true;
  }

  int f =
    (escapeMask & FRONT_BIT) ? -ESCAPE_SPEED :
    (escapeMask & BACK_BIT) ? ESCAPE_SPEED : 0;

  int x =
    (escapeMask & LEFT_BIT) ? ESCAPE_SPEED :
    (escapeMask & RIGHT_BIT) ? -ESCAPE_SPEED : 0;

  moveRobot(f, x);

  return true;
}

// ==========================================
// EEPROM FUNCTIONS
// ==========================================

int greenAddress(int slot) {

  return EEPROM.length() -
         2 * SLOT_SIZE +
         slot * SLOT_SIZE;
}

uint16_t greenCRC(const GreenRecord &r) {

  uint16_t crc = 0xFFFF;

  const byte *data = (const byte*)&r;

  for (size_t i = 0;
       i < offsetof(GreenRecord, checksum);
       i++) {

    crc = _crc16_update(crc, data[i]);
  }

  return crc;
}

bool readGreenSlot(int slot, GreenRecord &r) {

  int addr = greenAddress(slot);

  if (EEPROM.read(addr) != GREEN_VALID) {
    return false;
  }

  EEPROM.get(addr + 1, r);

  if (r.version != GREEN_VERSION ||
      r.margin != GREEN_MARGIN ||
      r.checksum != greenCRC(r)) {

    return false;
  }

  for (byte i = 0; i < 4; i++) {

    if (r.sensorChannels[i] != CHANNELS[i]) {
      return false;
    }

    for (byte j = 0; j < 4; j += 2) {

      int lo = r.bounds[i][j];
      int hi = r.bounds[i][j + 1];

      if (lo < -GREEN_MARGIN ||
          hi > 1000 + GREEN_MARGIN ||
          hi - lo < 2 * GREEN_MARGIN) {

        return false;
      }
    }
  }

  return true;
}

bool loadGreen() {

  GreenRecord r;

  for (int slot = 0; slot < 2; slot++) {

    if (!readGreenSlot(slot, r)) continue;

    if (activeSlot >= 0 &&
        (int32_t)(r.sequence - savedSequence) <= 0) {

      continue;
    }

    for (byte i = 0; i < 4; i++) {

      minRG[i] = r.bounds[i][0];
      maxRG[i] = r.bounds[i][1];

      minBG[i] = r.bounds[i][2];
      maxBG[i] = r.bounds[i][3];
    }

    activeSlot = slot;
    savedSequence = r.sequence;
  }

  return activeSlot >= 0;
}

bool saveGreen() {

  GreenRecord r = {};
  GreenRecord old;

  r.version = GREEN_VERSION;
  r.margin = GREEN_MARGIN;
  r.sequence = savedSequence + 1;

  for (byte i = 0; i < 4; i++) {

    r.sensorChannels[i] = CHANNELS[i];

    r.bounds[i][0] = minRG[i];
    r.bounds[i][1] = maxRG[i];

    r.bounds[i][2] = minBG[i];
    r.bounds[i][3] = maxBG[i];
  }

  // Avoid unnecessary EEPROM writes

  if (activeSlot >= 0 &&
      readGreenSlot(activeSlot, old) &&
      !memcmp(old.bounds, r.bounds, sizeof(r.bounds))) {

    return true;
  }

  r.checksum = greenCRC(r);

  int slot = activeSlot == 0 ? 1 : 0;

  int addr = greenAddress(slot);

  EEPROM.update(addr, 0);

  EEPROM.put(addr + 1, r);

  EEPROM.update(addr, GREEN_VALID);

  if (!readGreenSlot(slot, old) ||
      memcmp(&old, &r, sizeof(r))) {

    return false;
  }

  activeSlot = slot;
  savedSequence = r.sequence;

  return true;
}

// ==========================================
// AUTOMATIC GREEN VERIFICATION
// ==========================================

void armGreenCheck() {

  autoCheck = true;

  checkStarted = millis();

  checkRounds = 0;
  checkMask = 0;

  for (byte i = 0; i < 4; i++) {

    checkStamp[i] = colorUpdated[i];
  }

  Serial.println(
    F("Checking green for automatic start...")
  );
}

bool onGreen() {

  if (!colorsHealthy()) return false;

  for (byte i = 0; i < 4; i++) {

    if (color[i].white) return false;
  }

  return true;
}

// ==========================================
// STOP ROBOT
// ==========================================

void haltRobot() {

  resetTracking();

  skipBackup = false;
  lastSideRight = false;

  stopMotors();

  robotEnabled = false;
  starting = false;
  sampling = false;
  autoCheck = false;

  escapeMask = 0;
  blockedMask = 0;
  escapeActive = false;

  resetConfirmation();

  ballDirection = 0;
}

// ==========================================
// SERIAL COMMANDS
// ==========================================

void commands() {

  while (Serial.available()) {

    char c = Serial.read();

    // STOP

    if (c == 's' || c == 'S') {

      haltRobot();

      while (Serial.available()) {
        Serial.read();
      }

      Serial.println(F("ROBOT STOPPED"));

      return;
    }

    // GREEN CALIBRATION

    if (c == 'g' || c == 'G') {

      haltRobot();

      greenReady = false;
      sampling = true;

      commandTime = millis();
      sampleTime = millis();

      for (byte i = 0; i < 4; i++) {

        counts[i] = 0;

        minRG[i] = 1000;
        minBG[i] = 1000;

        maxRG[i] = 0;
        maxBG[i] = 0;
      }

      Serial.println(
        F("Sampling green. Keep still.")
      );
    }

    // MANUAL RESTART

    if ((c == 'a' || c == 'A') &&
        !starting &&
        !robotEnabled &&
        !autoCheck) {

      if (!greenReady) {

        Serial.println(
          F("Finish green calibration first.")
        );

        continue;
      }

      armGreenCheck();
    }
  }
}

// ==========================================
// GREEN CALIBRATION
// ==========================================

void sampleGreen() {

  if (millis() - commandTime > 5000) {

    haltRobot();

    Serial.println(
      F("GREEN CALIBRATION TIMEOUT")
    );

    return;
  }

  if (millis() - sampleTime < 65) return;

  sampleTime = millis();

  bool done = true;

  for (byte i = 0; i < 4; i++) {

    if (counts[i] >= 24) continue;

    if (!readColor(i)) {

      done = false;
      continue;
    }

    const ColorData &v = color[i];

    if (v.green <= v.red ||
        v.green <= v.blue) {

      haltRobot();

      Serial.print(SENSOR_NAMES[i]);

      Serial.println(
        F(" NOT GREEN. RETRY g")
      );

      return;
    }

    minRG[i] = min(minRG[i], v.rgRatio);
    maxRG[i] = max(maxRG[i], v.rgRatio);

    minBG[i] = min(minBG[i], v.bgRatio);
    maxBG[i] = max(maxBG[i], v.bgRatio);

    if (++counts[i] < 24) {

      done = false;
    }
  }

  if (!done) return;

  for (byte i = 0; i < 4; i++) {

    minRG[i] -= GREEN_MARGIN;
    maxRG[i] += GREEN_MARGIN;

    minBG[i] -= GREEN_MARGIN;
    maxBG[i] += GREEN_MARGIN;

    Serial.print(SENSOR_NAMES[i]);

    Serial.print(F(" RG: "));
    Serial.print(minRG[i]);
    Serial.print("-");
    Serial.print(maxRG[i]);

    Serial.print(F(" BG: "));
    Serial.print(minBG[i]);
    Serial.print("-");
    Serial.println(maxBG[i]);
  }

  sampling = false;

  if (saveGreen()) {

    Serial.println(
      F("GREEN SAVED IN EEPROM")
    );
  }

  else {

    Serial.println(
      F("EEPROM SAVE FAILED - RAM ONLY")
    );
  }

  greenReady = true;

  Serial.println(F("GREEN CALIBRATION COMPLETE"));

  armGreenCheck();
}

// ==========================================
// SERIAL MONITOR DEBUG
// ==========================================

void printDebug() {

  Serial.print(F("IR A0-A5: "));

  for (byte i = 0; i < 6; i++) {

    Serial.print(strength[i]);
    Serial.print(" ");
  }

  Serial.print(F("| DIR:"));
  Serial.print(ballDirection);

  Serial.print(F(" PEAK:"));
  Serial.print(rawPeak);

  Serial.print(F(" AVG:"));
  Serial.print(filteredPeak);

  Serial.print(F(" PWM:"));
  Serial.print(attackPWM);

  Serial.print(F(" YAW:"));
  Serial.print(mpu.getAngleZ());

  Serial.print(F(" TARGET:"));
  Serial.print(targetHeading);

  Serial.print(F(" ESCAPE:"));
  Serial.print(escapeMask);

  for (byte i = 0; i < 4; i++) {

    Serial.print(F(" | "));
    Serial.print(SENSOR_NAMES[i]);

    Serial.print(F(" RG:"));
    Serial.print(color[i].rgRatio);

    Serial.print(F(" BG:"));
    Serial.print(color[i].bgRatio);

    if (color[i].white) {

      Serial.print(F(" WHITE"));
    }

    else {

      Serial.print(F(" GREEN"));
    }
  }

  Serial.println();
}

// ==========================================
// SETUP
// ==========================================

void setup() {

  Serial.begin(115200);

  // Motor initialization

  pinMode(FR_IN1, OUTPUT);
  pinMode(FR_IN2, OUTPUT);

  pinMode(BR_IN1, OUTPUT);
  pinMode(BR_IN2, OUTPUT);

  pinMode(BL_IN1, OUTPUT);
  pinMode(BL_IN2, OUTPUT);

  pinMode(FL_IN1, OUTPUT);
  pinMode(FL_IN2, OUTPUT);

  stopMotors();

  // I2C initialization

  Wire.begin();

  Wire.setClock(100000);

  Wire.setWireTimeout(30000, false);

  Serial.println(F("======================"));
  Serial.println(F("ROBOCUP ATTACKER"));
  Serial.println(F("======================"));

  // MPU6050 initialization

  byte status = mpu.begin();

  if (status != 0) {

    Serial.println(F("MPU6050 FAILED"));

    while (true) {

      stopMotors();
      delay(100);
    }
  }

  Serial.println(F("Calibrating MPU6050..."));
  Serial.println(F("Keep robot stationary"));

  delay(1000);

  mpu.calcOffsets(true, true);

  mpu.update();

  targetHeading = mpu.getAngleZ();

  Serial.println(F("MPU6050 READY"));

  // Colour sensor initialization

  bool allReady = true;

  for (byte i = 0; i < 4; i++) {

    sensorReady[i] = initAPDS(i);

    Serial.print(SENSOR_NAMES[i]);

    if (sensorReady[i]) {

      Serial.println(F(": READY"));
    }

    else {

      Serial.println(F(": FAILED"));

      allReady = false;
    }
  }

  if (!allReady) {

    Serial.println(
      F("COLOR SENSOR INIT ERROR")
    );

    while (true) {

      stopMotors();
      delay(100);
    }
  }

  // Initial colour readings

  if (!initializeColorReadings()) {

    Serial.println(
      F("ROBOT STOPPED: COLOR INIT FAILED")
    );

    while (true) {

      stopMotors();
      delay(100);
    }
  }

  // IR initialization

  calibrateIR();

  // Load EEPROM calibration

  greenReady = loadGreen();

  if (greenReady) {

    Serial.println(
      F("GREEN LOADED FROM EEPROM")
    );

    armGreenCheck();
  }

  else {

    Serial.println(
      F("NO SAVED GREEN CALIBRATION")
    );

    Serial.println(
      F("PLACE ROBOT ON GREEN AND SEND g")
    );
  }
}

// ==========================================
// MAIN LOOP
// ==========================================

void loop() {

  mpu.update();

  commands();

  // Green calibration

  if (sampling) {

    sampleGreen();
    return;
  }

  // Update colour sensors

  updateColorSensors();

  // ======================================
  // AUTOMATIC START VERIFICATION
  // ======================================

  if (autoCheck) {

    if (millis() - checkStarted >= 2000UL) {

      haltRobot();

      Serial.println(
        F("START BLOCKED. CHECK GREEN.")
      );

      Serial.println(
        F("SEND g TO CALIBRATE OR a TO RETRY")
      );

      return;
    }

    if (!onGreen()) {

      checkRounds = 0;
      checkMask = 0;

      for (byte i = 0; i < 4; i++) {

        checkStamp[i] = colorUpdated[i];
      }

      return;
    }

    for (byte i = 0; i < 4; i++) {

      if (!(checkMask & (1 << i)) &&
          colorUpdated[i] - checkStamp[i]
          >= SAMPLE_GAP_MS) {

        checkStamp[i] = colorUpdated[i];

        checkMask |= 1 << i;
      }
    }

    if (checkMask == 15) {

      checkMask = 0;

      if (++checkRounds == 3) {

        autoCheck = false;
        starting = true;

        commandTime = millis();

        Serial.println(
          F("ALL GREEN - STARTING IN 3 SECONDS")
        );
      }
    }

    return;
  }

  // ======================================
  // START COUNTDOWN
  // ======================================

  if (starting) {

    if (!onGreen()) {

      haltRobot();

      Serial.println(
        F("START CANCELLED - NOT GREEN")
      );

      return;
    }

    if (millis() - commandTime < START_DELAY) {
      return;
    }

    starting = false;

    targetHeading = mpu.getAngleZ();

    robotEnabled = true;

    Serial.println(F("AUTO MODE STARTED"));
  }

  if (!robotEnabled) {

    stopMotors();
    return;
  }

  unsigned long now = millis();

  // ======================================
  // PRIORITY 1 - SENSOR HEALTH
  // ======================================

  if (!colorsHealthy()) {

    resetTracking();

    resetConfirmation();

    stopMotors();

    if (now - lastDebug >= DEBUG_INTERVAL) {

      lastDebug = now;

      Serial.println(
        F("WAITING FOR COLOR SENSOR DATA")
      );
    }

    return;
  }

  // ======================================
  // PRIORITY 2 - BOUNDARY ESCAPE
  // ======================================

  if (avoidBoundary()) {

    resetTracking();

    skipBackup = true;

    if (color[LEFT].white != color[RIGHT].white) {

      lastSideRight = color[LEFT].white;
    }
  }

  // ======================================
  // PRIORITY 3 - BALL TRACKING
  // ======================================

  else {

    int raw = readBallDirection();

    int confirmed = confirmBall(
      raw,
      rawPeak
    );

    if (confirmed) {

      ballDirection = confirmed;
    }

    else if (!raw &&
             misses == 1 &&
             ballDirection) {

      attackPWM = 0;

      stopMotors();

      return;
    }

    else {

      ballDirection = 0;
    }

    attackerLogic(ballDirection);
  }

  // ======================================
  // SERIAL MONITOR OUTPUT
  // ======================================

  if (now - lastDebug >= DEBUG_INTERVAL) {

    lastDebug = now;

    printDebug();
  }
}