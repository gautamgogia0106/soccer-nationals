# 58_2 | RoboCup Nationals soccer attacker

[Open the seven-page student guide](58_2-Guide.pdf) · [Motor wiring](#motor-wiring) · [Start a game](#start-a-game)

> **This is robot 58_2.** Its front floor sensor uses **CH3**. The turn correction sign is **+1**. Use the sketches in this folder with the pin pairs below.

## What to tell the judges

“Our robot follows flashes from a soccer ball. Six sensors look ahead and four look down. If the ball is ahead but the front floor sensor sees a line, the robot backs away first. When it loses the ball, it slides from side to side. The turn sensor helps it keep facing the way we aimed it.”

## Choose one sketch

Select **Arduino Mega 2560** in Arduino IDE and use **115200 baud**. Raise the wheels on a secure stand before uploading. Both tests start after two seconds, repeat at full power and ignore serial commands. Switch off motor power to stop them.

| Sketch | What to check |
|---|---|
| [individual.ino](individual/individual.ino) | Front right, back right, back left, then front left. Each turns both ways for three seconds per direction. |
| [movement.ino](movement/movement.ino) | Forward, backward, slide left, slide right. Each move lasts three seconds with stops in between. |
| [final.ino](final/final.ino) | Match program. Install **MPU6050_light** in Library Manager. This sketch can start on its own. |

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

1. Aim at the other goal before switching on. Keep the path clear, even if the ball is off. Opening Serial Monitor can reset the Mega.
2. Keep the robot flat and still. Cover the ball during startup. The turn sensor learns what stillness feels like. Check that all four floor sensors say `READY`. Turn on the ball after IR calibration.
3. **First use** — Place all four floor sensors over green at their usual height and send **g**. Each sensor takes 24 samples. Green must be stronger than red and blue. Look for `GREEN SAVED IN EEPROM`. The robot checks the field automatically.
4. **Same field** — Saved green ranges survive power loss. The robot needs three fresh rounds of green within two seconds. It then counts down for three seconds while checking green. At the end it remembers its heading and starts. No letter is needed if the checks pass.

| Letter in final.ino | Result |
|---|---|
| **s** | Stop or cancel startup. |
| **g** | Learn green again after a change in lighting, field or sensor position. Successful calibration starts the checks. |
| **a** | Retry after a stop or blocked start using the current calibration. |

## How it plays

**The field comes first.** Each floor sensor compares red and blue with green. Anything outside the learned green range counts as `WHITE`. A front boundary sends us backward. A front and left corner sends us backward and right. Opposite warnings stop us. The robot remembers the edge, waits for three fresh green rounds, continues inward for 250 ms and blocks movement back toward that edge for 400 ms. Readings over 100 ms old pause play.

**The ball gets a vote.** Each receiver scores the change between its highest and lowest readings. The strongest receiver and its neighbours help pick the direction. A score below 30 does not count. Three agreeing scans or two strong matching scans confirm a new ball. A missed scan stops a chase briefly.

| Serial Monitor | Meaning |
|---|---|
| DIR 1 / 3 / 5 / 7 / 9 | Left, forward-left, straight, forward-right, right |
| DIR 0 | No confirmed ball |
| PEAK / AVG | Latest strongest signal and smoothed score |
| PWM | Attack setting before steering, not measured wheel speed |
| YAW / TARGET | Current heading and saved aim in degrees |

A confirmed score below 75 uses 200 PWM. From 75 to 159 it uses 175. At 160 or above it uses 150 to line up or 230 to push straight ahead. Signal strength cannot tell us an exact distance.

**Search without spinning.** Wait 0.3 seconds, then back up for 0.5 seconds. Sweep toward the last known side, across and back toward the middle. Start left if unsure. The outward times grow from 0.6 to 0.9 to 1.2 seconds. The robot backs up for 0.3 seconds between levels, then repeats only the widest sweep. After a boundary escape, it skips backing up until it finds the ball.

**Keep the aim.** PD steering checks how far and how fast we turn. This build uses `CORRECTION_SIGN = 1`, KP 4.5 and KD 0.35. The robot cannot see the goal or correct a sideways push that leaves it pointing the same way.

## Check before a match

- For a stationary sensor test, set `ENABLE_MOTORS = false` in final.ino and upload. Restore true and upload again before playing.
- Check for front CH3, back CH0, left CH2 and right CH1. Accepted chip IDs are 0xAB, 0xA8, 0x9E and 0x9C. A responding address alone does not prove the ID can be read.
- In automatic mode, put a white strip under each sensor in turn. Only the matching name should change to WHITE. Remove the strip and check for GREEN.
- Move the ball from left to right. Look for the strongest readings to move from A0 toward A5. Check for DIR 5 with the ball centred.
- If steering makes a turn worse, stop and check the wheel directions and MPU mounting before changing settings.

