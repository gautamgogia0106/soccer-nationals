# 58_2 | RoboCup Nationals soccer attacker

[Open the eight-page student guide](58_2-Guide.pdf) · [Motor wiring](#motor-wiring) · [Start a game](#start-a-game)

> **This is robot 58_2.** Its front floor sensor uses **CH3**. The turn correction sign is **+1**. Use the sketches in this folder with the pin pairs below.

## What to tell the judges

“Our robot follows flashes from a soccer ball. Six sensors look ahead and four look down. If the ball is ahead but the front floor sensor sees a line, the robot backs away first. When it loses the ball, it backs up once for 0.3 seconds and then picks left or right at random. The turn sensor helps it keep facing the way we aimed it.”

## Choose one sketch

Select **Arduino Mega 2560** in Arduino IDE and use **115200 baud**. Raise the wheels on a secure stand before uploading. The individual and movement tests start after two seconds, repeat at full power and ignore serial commands. Switch off motor power to stop them.

| Sketch | What to check |
|---|---|
| [individual.ino](individual/individual.ino) | Front right, back right, back left, then front left. Each turns both ways for three seconds per direction. |
| [movement.ino](movement/movement.ino) | Forward, backward, slide left, slide right. Each move lasts three seconds with stops in between. |
| [final.ino](final/final.ino) | Match program. Install **MPU6050_light** in Library Manager. This sketch can start on its own. |
| [StrafeTest.ino](StrafeTest/StrafeTest.ino) | Waits for a number to test sliding. See [sideways tests](#test-sideways-movement). |

## Motor wiring

Switch off power before wiring. Read each pin pair in the order shown. All four forward direction settings are `+1`.

| Wheel | Mega pins | L298N board | Inputs | Outputs |
|---|---|---|---|---|
| Front right | D8, D10 | Right | IN1, IN2 | OUT1, OUT2 |
| Back right | D11, D12 | Right | IN3, IN4 | OUT3, OUT4 |
| Back left | D6, D7 | Left | IN1, IN2 | OUT1, OUT2 |
| Front left | D4, D5 | Left | IN3, IN4 | OUT3, OUT4 |

Enable both channels on each driver. Share ground between the boards. Use a suitable motor power supply and check board voltages with a coach before connecting power.

## Sensor wiring

```mermaid
flowchart LR
 M[Mega D20 SDA and D21 SCL] --- G[MPU6050 at 0x68]
 M --- T[TCA9548A at 0x70]
 T ---|SD3 and SC3| F[Front APDS9960]
 T ---|SD0 and SC0| B[Back APDS9960]
 T ---|SD2 and SC2| L[Left APDS9960]
 T ---|SD1 and SC1| R[Right APDS9960]
```

All four floor sensors use address `0x39`. The switch lets each one answer separately. The six front infrared receiver circuits connect to **A0, A1, A2, A3, A4, A5**, from the robot’s left to its right. Check voltage levels and use level shifting if required.

## Start a game

**After upgrading from the old green margin**, send **g** once on clean green. Keep wheels raised. The robot can start automatically even with no ball.

1. Aim at the other goal before switching on. Keep the path clear, even if the ball is off. Opening Serial Monitor can reset the Mega.
2. Keep the robot flat and still. Cover the ball during startup. The turn sensor learns what stillness feels like. Check that all four floor sensors say `READY`. Turn on the ball after IR calibration.
3. **First use** — Place all four floor sensors over green at their usual height and send **g**. Each sensor takes 24 samples. Green must be stronger than red and blue. Look for `Green stored in EEPROM.`. The robot checks the field automatically.
4. **Same field** — Saved green ranges survive power loss. The robot needs three fresh rounds of green within two seconds. It then counts down for three seconds while checking green. At the end it remembers its heading and starts. No letter is needed if the checks pass.

| Letter in final.ino | Result |
|---|---|
| **s** | Stop or cancel startup. |
| **g** | Learn green again after a change in lighting, field or sensor position. Successful calibration starts the checks. |
| **a** | Retry after a stop or blocked start using the current calibration. |

## How it plays

**The field comes first.** Green must be stronger than red and blue. If a sensor fails the green test, it shows `WHITE`. Readings older than 100 ms pause play.

| Which sensors see a boundary? | Which way do we go? |
|---|---|
| Front or back | Back up or go forward, away from the line. |
| Left or right | Slide to the other side. |
| Two sides that meet at a corner | Move diagonally away. Front and left together mean back and right. |
| Two opposite sides | Stop. The two directions disagree. |

**How long does it move away?** For 200 milliseconds, or one fifth of a second, even if the line clears early. If it still sees the line, it repeats. A new edge can change the direction and restart the timer immediately. For example, front and left together mean back and right. The three green rounds are only for starting up.

Each sensor compares red and blue with green. `RG` is red × 1,000 divided by green. `BG` uses blue instead of red. The code adds `GREEN_MARGIN = 100` to each highest score from the 24 samples. For example, if the highest RG was 510, the limit is 610. There is no lower cutoff. Green must still beat both red and blue. Test several green spots and the real white line because different surfaces can look alike to the sensors.

**The ball gets a vote.** Each receiver scores the change between its highest and lowest readings. The strongest receiver and its neighbours help pick the direction. A score below 30 does not count. Three agreeing scans or two strong matching scans confirm a new ball. A missed scan stops a chase briefly.

| Serial Monitor | Meaning |
|---|---|
| IR:1 / 3 / 5 / 7 / 9 | Left, forward-left, straight, forward-right, right |
| IR:0 | No confirmed ball |
| Peak / Avg | Latest strongest signal and smoothed score |
| AttackPWM | Attack setting before steering, not measured wheel speed |
| YAW / TARGET | Current heading and saved aim in degrees |

A confirmed score below 75 uses 200 PWM. From 75 to 159 it uses 175. At 160 or above it uses 150 to line up or 230 to push straight ahead. Signal strength cannot tell us an exact distance.

### Search without spinning

1. When the search starts, back up **once for 300 milliseconds**.
2. Pick left or right at random. Slide that way for **350 to 800 milliseconds**.
3. Pick again. Like tossing a coin, we can get the same side twice. Keep checking for the ball and the line.

A confirmed ball on clear ground ends the search. If a line interrupts the search, we resume with a slide. We also skip backing up after escaping a rear line. The rear sensor only sees the floor.

Search uses 120 PWM. Escape uses 210 PWM.

**Keep the aim.** PD steering checks how far and how fast we turn. This build uses `CORRECTION_SIGN = 1`, KP 4.5 and KD 0.35. The robot cannot see the goal or correct a sideways push that leaves it pointing the same way.

## Check before a match

- For a stationary sensor test, set `ENABLE_MOTORS = false` in final.ino and upload. Restore true and upload again before playing.
- Check for front CH3, back CH0, left CH2 and right CH1. Accepted chip IDs are 0xAB, 0xA8, 0x9E and 0x9C. A responding address alone does not prove the ID can be read.
- In automatic mode, put a white strip under each sensor in turn. Only the matching name should change to WHITE. Remove the strip and check for GREEN.
- Move the ball from left to right. Look for the strongest readings to move from A0 toward A5. Check for IR:5 with the ball centred.
- If steering makes a turn worse, stop and check the wheel directions and MPU mounting before changing settings.


## Test sideways movement

In **final.ino**, turn off the ball and keep all four sensors over green at normal height. In AUTO at **115200 baud**, look for `IR:0` and watch `MODE`. Seeing `AttackPWM:0` during search is normal.

| MODE | What it means |
|---|---|
| BACK, LEFT, RIGHT | The code is asking for a search move. Check the signed wheel commands after `FR BR BL FL:` for front right, back right, back left and front left. |
| TRACK | Check if bright lights are giving a false ball signal. |
| ESCAPE | Look for a sensor showing WHITE. |
| OPPOSITE_WHITE_STOP | Opposite sides see a line. Check sensor positions and calibration. |
| STALE | Floor readings are missing or too old. Check connections with power off. |
| DISABLED | `ENABLE_MOTORS` is false. Wheel numbers show planned commands only. |

To check the wheels alone, upload **StrafeTest.ino** on the stand. It ignores lines and waits for a number. Each move lasts **700 milliseconds**. Send **s** to stop early.

| Motor power (PWM) | Left | Right |
|---|---|---|
| 120 (game search) | 1 | 2 |
| 180 (stronger test) | 3 | 4 |

If the wheels spin on the stand but struggle on a clear floor at 120, check battery power and wheel drag. If one wheel turns the wrong way, switch off power and check its wires. Upload **final.ino** again before playing.
