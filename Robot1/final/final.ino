
#include <Arduino.h>
#include <Wire.h>
#include <EEPROM.h>
#include <util/crc16.h>
#include <MPU6050_light.h>
#include <math.h>

struct GreenRecord; // Arduino generates function declarations above the first function.

// =====================================
// ROBOCUP SOCCER 2V2 ATTACKER
// ARDUINO MEGA 2560
// 4 APDS9960 + TCA9548A
// MPU6050 + 6 ANALOG IR RECEIVERS
// =====================================

const bool ENABLE_MOTORS = true;

// =====================================
// MOTOR PINS
// =====================================

#define FR_IN1 4
#define FR_IN2 5

#define BR_IN1 3
#define BR_IN2 2

#define BL_IN1 11
#define BL_IN2 10

#define FL_IN1 9
#define FL_IN2 8

const int FR_FORWARD = 1;
const int BR_FORWARD = 1;
const int BL_FORWARD = 1;
const int FL_FORWARD = 1;

// =====================================
// SPEED SETTINGS
// =====================================

// IR scores are peak-to-peak ADC counts, not a distance measurement.
const int IR_MEDIUM = 75;
const int IR_STRONG = 160;
const int WEAK_PWM = 200;
const int MEDIUM_PWM = 175;
const int ALIGN_PWM = 150;
const int PUSH_PWM = 230;
const int ESCAPE_SPEED   = 210;
const int MAX_SPEED      = 230;

// =====================================
// MPU6050
// =====================================

MPU6050 mpu(Wire);

float targetHeading = 0;

const float HEADING_KP = 4.5f;
const float HEADING_KD = 0.35f;
const float HEADING_DEADBAND = 0.7f;

const int MAX_CORRECTION = 95;
const int CORRECTION_SIGN = -1;

// =====================================
// ANALOG IR
// =====================================

const byte irPins[6] = {A0,A1,A2,A3,A4,A5}; // robot left to right
const bool PULSED_IR = true; // false for smoothed analog outputs
const bool IR_RISES = true; // steady mode only
const int IR_THRESHOLD = 30; // ADC counts above background
int background[6], strength[6];

int ballDirection = 0;

// =====================================
// TCA9548A + APDS9960
// =====================================

#define TCA_ADDR  0x70
#define APDS_ADDR 0x39

#define FRONT 0
#define BACK  1
#define LEFT  2
#define RIGHT 3

const byte CHANNELS[4] = {
  7,  // FRONT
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

// =====================================
// Green is the only playable surface. Ratios are in thousandths.
const int GREEN_MARGIN = 60;
int minRG[4], maxRG[4], minBG[4], maxBG[4];

// APDS9960 REGISTERS
// =====================================

#define APDS_ENABLE  0x80
#define APDS_ATIME   0x81
#define APDS_CONTROL 0x8F
#define APDS_ID      0x92
#define APDS_STATUS  0x93

#define APDS_CDATAL  0x94
#define APDS_RDATAL  0x96
#define APDS_GDATAL  0x98
#define APDS_BDATAL  0x9A

// =====================================
// COLOR SENSOR DATA
// =====================================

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

bool sensorReady[4] = {
  false, false, false, false
};

unsigned long colorUpdated[4] = {
  0, 0, 0, 0
};

byte nextColorSensor = 0;

// =====================================
// TIMING
// =====================================

const unsigned long COLOR_INTERVAL = 5;
const unsigned long COLOR_FRESH_MS = 100;

const unsigned long ESCAPE_TIME = 250;
const unsigned long DEBUG_INTERVAL = 250;
const unsigned long START_DELAY = 3000;

unsigned long lastColorRead = 0;
unsigned long lastDebug = 0;

const unsigned long RECOVERY_MS = 400;
const unsigned long SAMPLE_GAP_MS = 32; // longer than 27.8 ms integration
const byte FRONT_BIT=1<<FRONT, BACK_BIT=1<<BACK;
const byte LEFT_BIT=1<<LEFT, RIGHT_BIT=1<<RIGHT;
byte escapeMask=0, blockedMask=0, freshMask=0, greenRounds=0;
unsigned long lastVote[4], clearSince=0, recoveryStart=0;

bool robotEnabled = false;
bool escapeActive = false;

// =====================================
// MOTOR CONTROL
// =====================================

void motor(int pin1, int pin2, int speedVal) {

  if (!ENABLE_MOTORS) {
    analogWrite(pin1, 0);
    analogWrite(pin2, 0);
    return;
  }

  speedVal = constrain(speedVal, -255, 255);

  if (speedVal > 0) {
    analogWrite(pin1, speedVal);
    analogWrite(pin2, 0);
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

// =====================================
// MPU6050 HEADING CORRECTION
// =====================================

float normalizeAngle(float angle) {

  while (angle > 180) angle -= 360;
  while (angle < -180) angle += 360;

  return angle;
}

int getCorrection() {

  float error = normalizeAngle(
    targetHeading - mpu.getAngleZ()
  );

  // Rate feedback damps a turn without differentiating wrapped angles.
  float rate = mpu.getGyroZ();
  if (fabs(error)<HEADING_DEADBAND && fabs(rate)<2.0f) return 0;
  int correction = (int)(CORRECTION_SIGN *
                         (HEADING_KP*error - HEADING_KD*rate));
  return constrain(correction, -MAX_CORRECTION, MAX_CORRECTION);
}

// =====================================
// OMNI WHEEL MOVEMENT
// =====================================

void moveRobot(int forwardSpeed, int strafeSpeed) {

  // Only limit tracking and search. Boundary escape always has priority.
  if (!escapeActive && blockedMask) {
    if (millis()-recoveryStart >= RECOVERY_MS) blockedMask=0;
    if ((forwardSpeed>0 && (blockedMask&FRONT_BIT)) ||
        (forwardSpeed<0 && (blockedMask&BACK_BIT))) forwardSpeed=0;
    if ((strafeSpeed>0 && (blockedMask&RIGHT_BIT)) ||
        (strafeSpeed<0 && (blockedMask&LEFT_BIT))) strafeSpeed=0;
    if (!forwardSpeed && !strafeSpeed) { stopMotors(); return; }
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

void forwardLeft(int speedVal) {
  moveRobot(speedVal, -speedVal);
}

void forwardRight(int speedVal) {
  moveRobot(speedVal, speedVal);
}

void backwardLeft(int speedVal) {
  moveRobot(-speedVal, -speedVal);
}

void backwardRight(int speedVal) {
  moveRobot(-speedVal, speedVal);
}

// =====================================
// TCA9548A
// =====================================

bool selectChannel(byte channel) {

  Wire.beginTransmission(TCA_ADDR);
  Wire.write((byte)0);

  if (Wire.endTransmission() != 0)
    return false;

  Wire.beginTransmission(TCA_ADDR);
  Wire.write((byte)(1 << channel));

  return Wire.endTransmission() == 0;
}

bool disableTCAChannels() {

  Wire.beginTransmission(TCA_ADDR);
  Wire.write((byte)0);

  return Wire.endTransmission() == 0;
}

// =====================================
// APDS REGISTER FUNCTIONS
// =====================================

bool writeAPDS(byte reg, byte value) {

  Wire.beginTransmission(APDS_ADDR);
  Wire.write(reg);
  Wire.write(value);

  return Wire.endTransmission() == 0;
}

int readAPDS(byte reg) {

  Wire.beginTransmission(APDS_ADDR);
  Wire.write(reg);

  if (Wire.endTransmission(false) != 0)
    return -1;

  if (Wire.requestFrom(
      (uint8_t)APDS_ADDR,
      (uint8_t)1) != 1)
    return -1;

  return Wire.read();
}

bool read16(byte reg, uint16_t &value) {

  int low = readAPDS(reg);
  int high = readAPDS(reg + 1);

  if (low < 0 || high < 0)
    return false;

  value = (uint16_t)low |
          ((uint16_t)high << 8);

  return true;
}

// =====================================
// INITIALIZE APDS9960
// =====================================

bool initAPDS(byte index) {

  Serial.print(SENSOR_NAMES[index]);
  Serial.print(F(" CH"));
  Serial.print(CHANNELS[index]);

  if (!selectChannel(CHANNELS[index])) {
    Serial.println(F(" TCA ERROR"));
    return false;
  }

  delay(10);
  int id = readAPDS(APDS_ID);
  if (id < 0) {
    Serial.println(F(" ID READ FAILED"));
    return false;
  }

  Serial.print(F(" ID: 0x"));
  Serial.println(id, HEX);
  if (id != 0x9E && id != 0xAB && id != 0xA8 && id != 0x9C) {
    Serial.print(SENSOR_NAMES[index]);
    Serial.println(F(" ID ERROR"));
    return false;
  }

  bool ok = true;

  ok &= writeAPDS(APDS_ENABLE, 0x00);
  delay(10);

  ok &= writeAPDS(APDS_ATIME, 0xF6);
  ok &= writeAPDS(APDS_CONTROL, 0x02);
  ok &= writeAPDS(APDS_ENABLE, 0x03);

  delay(50);

  return ok;
}

// =====================================
// WHITE DETECTION
// =====================================

bool detectWhite(
  byte index,
  uint16_t r,
  uint16_t g,
  uint16_t b,
  int &rg,
  int &bg
) {

  if (!g) { rg=bg=0; return true; }
  rg = min(32767L, (long)r*1000/g);
  bg = min(32767L, (long)b*1000/g);
  // WHITE in the monitor means any colour outside the green range.
  return g<=r || g<=b || rg<minRG[index] || rg>maxRG[index] ||
         bg<minBG[index] || bg>maxBG[index];
}

// =====================================
// READ COLOR SENSOR
// =====================================

bool readColor(byte index) {

  if (!selectChannel(CHANNELS[index]))
    return false;

  int status = readAPDS(APDS_STATUS);

  if (status < 0)
    return false;

  // Measurement not yet ready.
  // Keep previous reading if available.
  if (!(status & 0x01))
    return false;

  uint16_t c, r, g, b;

  bool ok =
    read16(APDS_CDATAL, c) &&
    read16(APDS_RDATAL, r) &&
    read16(APDS_GDATAL, g) &&
    read16(APDS_BDATAL, b);

  if (!ok)
    return false;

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
  if (escapeActive && !white && !(freshMask & (1<<index)) &&
      colorUpdated[index]-lastVote[index] >= SAMPLE_GAP_MS) {
    lastVote[index]=colorUpdated[index];
    freshMask |= 1<<index;
  }

  return true;
}

// =====================================
// UPDATE COLOR SENSORS
// =====================================

void updateColorSensors() {

  unsigned long now = millis();

  if (now - lastColorRead < COLOR_INTERVAL)
    return;

  lastColorRead = now;

  byte index = nextColorSensor;

  if (sensorReady[index]) {

    // Do not invalidate a previous reading
    // because of one failed attempt.
    // colorsHealthy() checks its age.
    readColor(index);
  }

  nextColorSensor =
    (nextColorSensor + 1) % 4;
}

// =====================================
// CHECK SENSOR HEALTH
// =====================================

bool colorsHealthy() {

  unsigned long now = millis();

  for (byte i = 0; i < 4; i++) {

    if (!sensorReady[i])
      return false;

    if (!color[i].valid)
      return false;

    if (now - colorUpdated[i] > COLOR_FRESH_MS)
      return false;
  }

  return true;
}

// =====================================
// INITIAL COLOR READ WITH RETRIES
// =====================================

bool initializeColorReadings() {

  Serial.println(
    "Waiting for color sensor data..."
  );

  for (byte i = 0; i < 4; i++) {

    bool success = false;

    for (byte attempt = 0; attempt < 10; attempt++) {

      if (readColor(i)) {
        success = true;
        break;
      }

      delay(30);
    }

    if (!success) {

      Serial.print("COLOR READ FAILED: ");
      Serial.println(SENSOR_NAMES[i]);

      return false;
    }

    Serial.print(SENSOR_NAMES[i]);
    Serial.println(" COLOR DATA READY");
  }

  return true;
}

// =====================================
// ANALOG IR V2
// =====================================

void calibrateIR() {
  Serial.println("Keep ball off or covered for IR calibration");
  delay(1000);
  for (byte n=0; n<32; ++n) {
    for (byte i=0; i<6; ++i)
      background[i] += analogRead(irPins[i]);
    mpu.update();
  }
  for (byte i=0; i<6; ++i) background[i] /= 32;
  Serial.println("IR calibration done");
}

int rawPeak=0;
int readBallDirection() {
  int peak = 0, best = 0;
  for (byte i=0; i<6; ++i) {
    analogRead(irPins[i]); // settle ADC after switching inputs
    int low=1023, high=0, sum=0;
    for (byte n=0; n<10; ++n) {
      int v=analogRead(irPins[i]);
      low=min(low,v);
      high=max(high,v);
      sum+=v;
    }
    int delta=sum/10-background[i];
    strength[i]=PULSED_IR ? high-low : max(0,(IR_RISES ? delta : -delta));
    if (strength[i]>peak) {
      peak=strength[i];
      best=i;
    }
  }
  rawPeak=peak;
  if (peak<IR_THRESHOLD) return 0;
  // Only interpolate around the strongest receiver.
  int total=0;
  long weighted=0;
  for (int i=0; i<6; ++i) {
    if (abs(i-best)>1 || strength[i]<IR_THRESHOLD) continue;
    total+=strength[i];
    weighted+=(2*i-5)*long(strength[i]);
  }
  if (abs(weighted)*2<=total) return 5;
  if (weighted<=-4L*total) return 1;
  if (weighted>=4L*total) return 9;
  return weighted<0 ? 3 : 7;
}

// =====================================
// WHITE BOUNDARY ESCAPE
// =====================================

bool contradictory(byte mask) {
  return ((mask&FRONT_BIT) && (mask&BACK_BIT)) ||
         ((mask&LEFT_BIT) && (mask&RIGHT_BIT));
}

void resetConfirmation() {
  greenRounds=freshMask=0;
  for (byte i=0;i<4;i++) lastVote[i]=colorUpdated[i];
}

bool avoidBoundary() {
  byte seen=0;
  for (byte i=0;i<4;i++) if (color[i].white) seen |= 1<<i;
  unsigned long now=millis();
  if (seen) {
    escapeActive=true;
    resetConfirmation();
    // Remember the first edge. Add adjacent edges, never reverse on conflict.
    if (contradictory(seen | escapeMask)) {
      stopMotors();
      return true;
    }
    escapeMask |= seen;
  } else {
    if (!escapeActive) return false;
    if (greenRounds<3 && freshMask==15) {
      freshMask=0;
      if (++greenRounds==3) clearSince=now;
    }
    if (greenRounds==3 && now-clearSince>=ESCAPE_TIME) {
      blockedMask=escapeMask;
      recoveryStart=now;
      escapeActive=false;
      escapeMask=0;
      return false;
    }
  }
  if (!escapeMask) { stopMotors(); return true; }
  int f=(escapeMask&FRONT_BIT) ? -ESCAPE_SPEED :
        (escapeMask&BACK_BIT) ? ESCAPE_SPEED : 0;
  int x=(escapeMask&LEFT_BIT) ? ESCAPE_SPEED :
        (escapeMask&RIGHT_BIT) ? -ESCAPE_SPEED : 0;
  moveRobot(f,x);
  return true;
}

// ATTACKER BALL TRACKING
// =====================================

const int SEARCH_SPEED = 120;
const unsigned long SEARCH_WAIT_MS = 300;
const unsigned long SEARCH_BACK_MS = 500;
const unsigned long STEP_BACK_MS = 300;
const unsigned long SEARCH_RADII_MS[] = {600, 900, 1200};
const byte SEARCH_LEVELS = sizeof(SEARCH_RADII_MS)/sizeof(SEARCH_RADII_MS[0]);
bool searching=false, lastSideRight=false, skipBackup=false;
unsigned long lostAt=0;
int candidate=0, filteredPeak=0, attackPWM=0;
byte votes=0, strongVotes=0, misses=0;

void resetTracking() {
  candidate=ballDirection=filteredPeak=rawPeak=attackPWM=0;
  votes=strongVotes=misses=0;
  searching=false;
}

// Confirm matching scans. Once locked, require two votes to change sector.
// Stop on a missing scan, but keep the lock through one brief dropout.
int confirmBall(int raw, int peak) {
  if (!raw) {
    candidate=votes=strongVotes=0;
    if (misses<2) ++misses;
    if (misses>=2) filteredPeak=0;
    return 0;
  }
  bool resume = misses==1 && filteredPeak>0 && raw==ballDirection;
  misses=0;
  if (candidate!=raw) {
    candidate=raw;
    votes=strongVotes=0;
  }
  if (votes<3) ++votes;
  if (peak<IR_STRONG) strongVotes=0;
  else if (strongVotes<2) ++strongVotes;

  if (ballDirection && filteredPeak) {
    if (raw!=ballDirection && votes<2) return ballDirection;
  } else if (!resume && votes<3 && strongVotes<2) {
    return 0;
  }
  filteredPeak=filteredPeak ? (3L*filteredPeak+peak+2)/4 : peak;
  return raw;
}

int chooseAttackPWM(int direction, int peak) {
  if (peak<IR_MEDIUM) return WEAK_PWM;
  if (peak<IR_STRONG) return MEDIUM_PWM;
  return direction==5 ? PUSH_PWM : ALIGN_PWM;
}

// Search in expanding timed sideways sweeps.
// Each sweep starts and ends near its midpoint. No deliberate yaw command.
// The rear sensor sees field colour only, not obstacles or free distance.
void searchForBall() {
  unsigned long now=millis();
  if (!searching) {
    searching=true;
    lostAt=now;
  }
  unsigned long t=now-lostAt;
  if (t<SEARCH_WAIT_MS) { stopMotors(); return; }
  t-=SEARCH_WAIT_MS;
  for (byte i=0; i<SEARCH_LEVELS; ++i) {
    if (!skipBackup) {
      unsigned long backTime = i==0 ? SEARCH_BACK_MS : STEP_BACK_MS;
      if (t<backTime) { backward(SEARCH_SPEED); return; }
      t-=backTime;
    }
    unsigned long radius=SEARCH_RADII_MS[i];
    // Repeat only the widest sweep. Do not keep backing up.
    if (i==SEARCH_LEVELS-1) t%=4*radius;
    if (t<4*radius) {
      bool firstSide=(t<radius || t>=3*radius);
      if (firstSide==lastSideRight) strafeRight(SEARCH_SPEED);
      else strafeLeft(SEARCH_SPEED);
      return;
    }
    t-=4*radius;
  }
}

void attackerLogic(int direction) {
  attackPWM=0;
  if (!direction) { searchForBall(); return; }
  searching=skipBackup=false;
  if (direction!=5) lastSideRight=direction>5;
  attackPWM=chooseAttackPWM(direction,filteredPeak);
  // Split the wheel budget across diagonal axes before yaw correction.
  int side=attackPWM/2;
  switch (direction) {
    case 1: strafeLeft(attackPWM); break;
    case 3: moveRobot(attackPWM-side,-side); break;
    case 5: forward(attackPWM); break;
    case 7: moveRobot(attackPWM-side,side); break;
    case 9: strafeRight(attackPWM); break;
    default: stopMotors(); break;
  }
}

// =====================================
// SERIAL DEBUG
// =====================================

void printDebug() {

  Serial.print(" Last IR strengths A0-A5: ");
  for (byte i=0;i<6;i++) { Serial.print(strength[i]); Serial.print(" "); }
  Serial.print("IR:");
  Serial.print(ballDirection);
  Serial.print(F(" Peak:")); Serial.print(rawPeak);
  Serial.print(F(" Avg:")); Serial.print(filteredPeak);
  Serial.print(F(" AttackPWM:")); Serial.print(attackPWM);

  Serial.print(" | YAW:");
  Serial.print(mpu.getAngleZ());

  Serial.print(" | TARGET:");
  Serial.print(targetHeading);

  Serial.print(" | ESCAPE:");
  Serial.print((int)escapeMask);

  for (byte i = 0; i < 4; i++) {

    Serial.print(" | ");
    Serial.print(SENSOR_NAMES[i]);
    Serial.print(":");

    if (!color[i].valid) {
      Serial.print("INVALID");
      continue;
    }

    Serial.print(color[i].clear);

    Serial.print(" RG:");
    Serial.print(color[i].rgRatio);

    Serial.print(" BG:");
    Serial.print(color[i].bgRatio);

    Serial.print(
      color[i].white ? "(WHITE)" : "(GREEN)"
    );
  }

  Serial.println();
}

// =====================================
// SETUP
// =====================================

bool greenReady=false, sampling=false, starting=false;
bool autoCheck=false;
unsigned long checkStarted=0, checkStamp[4];
byte checkRounds=0, checkMask=0;

void armGreenCheck() {
  autoCheck=true;
  checkStarted=millis();
  checkRounds=checkMask=0;
  for (byte i=0;i<4;i++) checkStamp[i]=colorUpdated[i];
  Serial.println(F("Checking green for automatic start. s cancels."));
}

bool onGreen() {
  if (!colorsHealthy()) return false;
  for (byte i=0;i<4;i++) if (color[i].white) return false;
  return true;
}

// Two 64-byte slots at the end of Mega EEPROM. Store final ranges once,
// after a complete g command. Write the commit marker last.
const byte GREEN_VALID=0xA5;
const byte GREEN_VERSION=1;
const int SLOT_SIZE=64;
struct GreenRecord {
  uint32_t sequence;
  int16_t bounds[4][4];
  uint16_t margin;
  byte version;
  byte sensorChannels[4];
  uint16_t checksum;
};
static_assert(sizeof(GreenRecord)+1<=SLOT_SIZE, "Green record too large");
int activeSlot=-1;
uint32_t savedSequence=0;

int greenAddress(int slot) {
  return EEPROM.length()-2*SLOT_SIZE+slot*SLOT_SIZE;
}

uint16_t greenCRC(const GreenRecord &r) {
  uint16_t crc=0xFFFF;
  const byte *data=(const byte*)&r;
  for (size_t i=0;i<offsetof(GreenRecord,checksum);++i)
    crc=_crc16_update(crc,data[i]);
  return crc;
}

bool readGreenSlot(int slot, GreenRecord &r) {
  int addr=greenAddress(slot);
  if (EEPROM.read(addr)!=GREEN_VALID) return false;
  EEPROM.get(addr+1,r);
  if (r.version!=GREEN_VERSION || r.margin!=GREEN_MARGIN ||
      r.checksum!=greenCRC(r)) return false;
  for (byte i=0;i<4;i++) {
    if (r.sensorChannels[i]!=CHANNELS[i]) return false;
    for (byte j=0;j<4;j+=2) {
      int lo=r.bounds[i][j], hi=r.bounds[i][j+1];
      if (lo < -GREEN_MARGIN || hi>1000+GREEN_MARGIN ||
          hi-lo<2*GREEN_MARGIN) return false;
    }
  }
  return true;
}

bool loadGreen() {
  GreenRecord r;
  for (int slot=0;slot<2;slot++) {
    if (!readGreenSlot(slot,r)) continue;
    if (activeSlot>=0 && (int32_t)(r.sequence-savedSequence)<=0) continue;
    for (byte i=0;i<4;i++) {
      minRG[i]=r.bounds[i][0]; maxRG[i]=r.bounds[i][1];
      minBG[i]=r.bounds[i][2]; maxBG[i]=r.bounds[i][3];
    }
    activeSlot=slot;
    savedSequence=r.sequence;
  }
  return activeSlot>=0;
}

bool saveGreen() {
  GreenRecord r={}, old;
  r.version=GREEN_VERSION;
  r.margin=GREEN_MARGIN;
  r.sequence=savedSequence+1;
  for (byte i=0;i<4;i++) {
    r.sensorChannels[i]=CHANNELS[i];
    r.bounds[i][0]=minRG[i]; r.bounds[i][1]=maxRG[i];
    r.bounds[i][2]=minBG[i]; r.bounds[i][3]=maxBG[i];
  }
  if (activeSlot>=0 && readGreenSlot(activeSlot,old) &&
      !memcmp(old.bounds,r.bounds,sizeof(r.bounds))) return true;
  r.checksum=greenCRC(r);
  int slot=(activeSlot==0 ? 1 : 0);
  int addr=greenAddress(slot);
  EEPROM.update(addr,0);
  EEPROM.put(addr+1,r);
  EEPROM.update(addr,GREEN_VALID);
  if (!readGreenSlot(slot,old) || memcmp(&old,&r,sizeof(r))) return false;
  activeSlot=slot;
  savedSequence=r.sequence;
  return true;
}

void setup() {

  Serial.begin(115200);

  pinMode(FR_IN1, OUTPUT);
  pinMode(FR_IN2, OUTPUT);

  pinMode(BR_IN1, OUTPUT);
  pinMode(BR_IN2, OUTPUT);

  pinMode(BL_IN1, OUTPUT);
  pinMode(BL_IN2, OUTPUT);

  pinMode(FL_IN1, OUTPUT);
  pinMode(FL_IN2, OUTPUT);

  stopMotors();

  Wire.begin();
  Wire.setClock(100000);
  Wire.setWireTimeout(30000, false);

  Serial.println("==========================");
  Serial.println("ROBOCUP ATTACKER");
  Serial.println("4 APDS9960");
  Serial.println("==========================");

  // MPU6050 initialization
  byte status = mpu.begin();

  if (status != 0) {

    Serial.println("MPU6050 FAILED");

    while (true) {
      stopMotors();
      delay(100);
    }
  }

  Serial.println("Calibrating MPU6050...");
  Serial.println("Keep robot stationary");

  delay(1000);

  mpu.calcOffsets(true, true);
  mpu.update();

  targetHeading = mpu.getAngleZ();

  Serial.println("MPU6050 READY");

  // Initialize all four APDS9960 sensors
  bool allReady = true;

  for (byte i = 0; i < 4; i++) {

    sensorReady[i] = initAPDS(i);

    Serial.print(SENSOR_NAMES[i]);
    Serial.print(": ");

    Serial.println(
      sensorReady[i] ? "READY" : "FAILED"
    );

    if (!sensorReady[i])
      allReady = false;
  }

  if (!allReady) {

    Serial.println("COLOR SENSOR INIT ERROR");

    while (true) {
      stopMotors();
      delay(100);
    }
  }

  // Initial readings with retry
  if (!initializeColorReadings()) {

    Serial.println(
      "ROBOT STOPPED: COLOR INIT FAILED"
    );

    while (true) {
      stopMotors();
      delay(100);
    }
  }

  calibrateIR();
  greenReady=loadGreen();
  if (greenReady) Serial.println(F("Green loaded from EEPROM. Keep clear."));
  else Serial.println(F("No valid green profile. Send g on green first."));
  if (greenReady) armGreenCheck();
}


unsigned long commandTime, sampleTime;
byte counts[4];


void haltRobot() {
  resetTracking();
  skipBackup = lastSideRight = false;
  stopMotors();
  robotEnabled=starting=sampling=autoCheck=false;
  escapeMask=blockedMask=0;
  escapeActive=false;
  resetConfirmation();
  ballDirection=0;
}

void commands() {
  while (Serial.available()) {
    char c=Serial.read();
    if (c=='s' || c=='S') {
      haltRobot();
      while (Serial.available()) Serial.read();
      Serial.println(F("STOPPED"));
      return;
    }
    if (c=='g' || c=='G') {
      haltRobot();
      greenReady=false;
      sampling=true;
      commandTime=sampleTime=millis();
      for (byte i=0;i<4;i++) {
        counts[i]=0;
        minRG[i]=minBG[i]=1000;
        maxRG[i]=maxBG[i]=0;
      }
      Serial.println(F("Sampling green. Keep still."));
    }
    if ((c=='a' || c=='A') && !starting && !robotEnabled && !autoCheck) {
      if (!greenReady) {
        Serial.println(F("Finish g calibration first."));
        continue;
      }
      armGreenCheck();
    }
  }
}

void sampleGreen() {
  if (millis()-commandTime>5000) {
    haltRobot();
    Serial.println(F("Green timeout. Check sensors and retry g."));
    return;
  }
  if (millis()-sampleTime<65) return;
  sampleTime=millis();
  bool done=true;
  for (byte i=0;i<4;i++) {
    if (counts[i]>=24) continue;
    if (!readColor(i)) { done=false; continue; }
    const ColorData &v=color[i];
    if (v.green<=v.red || v.green<=v.blue) {
      haltRobot();
      Serial.print(SENSOR_NAMES[i]);
      Serial.println(F(" not green. Check green surface and retry g."));
      return;
    }
    minRG[i]=min(minRG[i],v.rgRatio);
    maxRG[i]=max(maxRG[i],v.rgRatio);
    minBG[i]=min(minBG[i],v.bgRatio);
    maxBG[i]=max(maxBG[i],v.bgRatio);
    if (++counts[i]<24) done=false;
  }
  if (!done) return;
  for (byte i=0;i<4;i++) {
    minRG[i]-=GREEN_MARGIN; maxRG[i]+=GREEN_MARGIN;
    minBG[i]-=GREEN_MARGIN; maxBG[i]+=GREEN_MARGIN;
    Serial.print(SENSOR_NAMES[i]); Serial.print(F(" RG range "));
    Serial.print(minRG[i]); Serial.print('-'); Serial.print(maxRG[i]);
    Serial.print(F(" BG range "));
    Serial.print(minBG[i]); Serial.print('-'); Serial.println(maxBG[i]);
  }
  sampling=false;
  if (saveGreen()) Serial.println(F("Green stored in EEPROM."));
  else Serial.println(F("EEPROM save failed. Current calibration in RAM only."));
  greenReady=true;
  Serial.println(F("Green ready."));
  armGreenCheck();
}

void loop() {
  mpu.update();
  commands();
  if (sampling) { sampleGreen(); return; }
  updateColorSensors();
  if (autoCheck) {
    // Only count reads taken after the calibration ranges were loaded.
    if (millis()-checkStarted>=2000UL) {
      haltRobot();
      Serial.println(F("Start blocked. Check field. g recalibrates, a retries."));
      return;
    }
    if (!onGreen()) {
      checkRounds=checkMask=0;
      for (byte i=0;i<4;i++) checkStamp[i]=colorUpdated[i];
      return;
    }
    for (byte i=0;i<4;i++) {
      if (!(checkMask & (1<<i)) &&
          colorUpdated[i]-checkStamp[i]>=SAMPLE_GAP_MS) {
        checkStamp[i]=colorUpdated[i];
        checkMask |= 1<<i;
      }
    }
    if (checkMask==15) {
      checkMask=0;
      if (++checkRounds==3) {
        autoCheck=false;
        starting=true;
        commandTime=millis();
        Serial.println(F("All green. Auto in 3 seconds. s cancels."));
      }
    }
    return;
  }
  if (starting) {
    if (!onGreen()) {
      haltRobot();
      Serial.println(F("Start cancelled. Check green. a retries, g recalibrates."));
      return;
    }
    if (millis()-commandTime<START_DELAY) return;
    starting=false;
    targetHeading=mpu.getAngleZ();
    robotEnabled=true;
    Serial.println(F("AUTO"));
  }
  if (!robotEnabled) return;
  unsigned long now=millis();

  // Stop if sensor readings become stale
  if (!colorsHealthy()) {
    resetTracking();
    resetConfirmation();
    stopMotors();

    if (now - lastDebug >= DEBUG_INTERVAL) {
      lastDebug = now;

      Serial.println(
        "WAITING FOR COLOR SENSOR DATA"
      );

      printDebug();
    }

    return;
  }

  // PRIORITY 2: Avoid white boundary
  if (avoidBoundary()) {
    // After escape, avoid backing straight into the line again.
    resetTracking();
    skipBackup = true;
    if (color[LEFT].white != color[RIGHT].white)
      lastSideRight = color[LEFT].white;
  } else {

    // PRIORITY 3: Track the ball
    int raw=readBallDirection();
    int confirmed=confirmBall(raw,rawPeak);
    if (confirmed) ballDirection=confirmed;
    else if (!raw && misses==1 && ballDirection) {
      attackPWM=0;
      stopMotors();
      return;
    } else ballDirection=0;

    attackerLogic(ballDirection);
  }

  // Debug output
  if (now - lastDebug >= DEBUG_INTERVAL) {
    lastDebug = now;
    printDebug();
  }
}
