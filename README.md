# RoboCup Nationals | Robot 1

[Download the 9-page Robot 1 student guide (PDF)](Soccer-Nationals.pdf) · [ForwardHold test](#forwardhold-test) · [Robot 58_2](58_2/)

**Using the updated sketch?** Check the floor sensor sockets first. Front uses CH1, back CH7, left CH3 and right CH0. If your saved readings used different channels or the old margin, teach green once with **g**.

> **Automatic start:** Aim the robot and clear its path before switching on, resetting or uploading. With saved green readings it can start on its own, even without a ball. [First setup and restart instructions](#get-ready-for-a-game)

<a href="Soccer-Nationals-QR.png"><img src="Soccer-Nationals-QR.png" width="220" alt="QR code for the RoboCup Nationals soccer robot GitHub repository"></a>

Scan to open the code, wiring diagrams and student guide on your phone. [Download the full-size QR code](https://raw.githubusercontent.com/gautamgogia0106/soccer-nationals/main/Soccer-Nationals-QR.png).

Our robot looks for a ball using six sensors across its front. Four floor sensors check for the green we taught them. **Only a match counts as playable ground.** The screen calls everything else `WHITE`, even a red or blue strip.

**Calibration means teaching the robot what to expect.** Before a game, we show it what standing still feels like, what the green floor looks like and which way to face.

## What I would tell the judges

> Our robot is a soccer attacker. We teach it the field colour once. It remembers green even after we switch it off. We aim at the other goal before switching it on. Then an Arduino Mega makes the driving decisions.
>
> These six sensors across the front look for flashes of invisible light from the ball. If the ball is a little to the right, the robot moves forward and right. When the signal is strong and straight ahead, we use our fastest push.
>
> Watch what happens if the ball is ahead but the front floor sensor sees white. We treat any colour outside our green range like a white line. The robot backs away, even though that takes it away from the ball. We put the line check first in our code because we want to stay on the field.
>
> If we lose the ball, the robot backs up once for 0.3 seconds. Then it picks left or right at random and slides. It can search without spinning because the wheels have little rollers. A turn sensor helps the robot keep facing the way we aimed it.

**Try pointing to each part as you speak.** Start with the six front sensors, then show a floor sensor, a wheel and the turn sensor.

## How final.ino works, step by step

Open [final.ino](Robot1/final/final.ino) to follow along. The words in grey are names you can search for in the code.

### 1. Get ready once, then keep checking

`setup()` runs once when we switch on or reset the robot. It stops the wheels, checks the sensors and starts calibration. It checks the green readings saved in memory. The first time, we send **g** to teach it green. After three fresh rounds of green and a three-second countdown, it remembers which way it is facing and starts by itself.

`loop()` repeats while the robot has power. Each time around, it checks how far the robot has turned and listens for our letters. In a game, it asks these questions in order.

| Question | What happens next? |
|---|---|
| Did we send **s**? | Stop and wait for another command. |
| Are the floor readings missing or too old? | Stop until fresh readings arrive. |
| Does a sensor see something outside its green range, or are we still moving away from one? | Finish dealing with the line first. |
| Can we see the ball? | Move toward it. |
| No ball in sight? | Start or continue the search. |

Then it checks again. That is why the robot can change its mind halfway through a move.

### 2. Stay on the field

Four colour sensors look down at the front, back, left and right. They all use the same electronic address. A small switch called the TCA9548A lets the Arduino talk to one at a time. Imagine four students with the same name. The switch picks which one gets to answer.

The Arduino tries the next sensor every 5 milliseconds. Each sensor collects light for about 28 milliseconds, so two quick checks may see the same reading. If any reading is over 100 milliseconds old during play, the wheels stop until fresh readings arrive.

**How does the robot recognise green?** Each sensor learns its own range for red compared with green and blue compared with green. Green must be stronger than both other colours, and neither comparison can go above its own limit. If either test fails, `detectWhite()` reports a boundary. It does not need to name the colour.

`avoidBoundary()` chooses a way out.

| Which sensors see a boundary? | Which way do we go? |
|---|---|
| Front or back | Back up or go forward, away from the line. |
| Left or right | Slide to the other side. |
| Two sides that meet at a corner | Move diagonally away. Front and left together mean back and right. |
| Two opposite sides | Stop. The two directions disagree. |

**How long does it move away?** For 200 milliseconds, or one fifth of a second, even if the line clears early. If it still sees the line, it repeats. A new edge can change the direction and restart the timer immediately. For example, front and left together mean back and right. The three green rounds are only for starting up.

### 3. Find the ball with six sensors

`readBallDirection()` reads each front sensor 10 times. It takes the biggest reading and subtracts the smallest. This tells us how much the light changed.

**Try the maths.** If a sensor reads as low as 100 and as high as 180, its score is 80. If every score is below 30, the robot says it cannot see the ball.

The robot picks the strongest sensor and checks its closest neighbours. Scores below 30 do not count. A stronger score gets a bigger vote. For example, if the two middle sensors both score 80 and the others score 10, the middle votes balance. The robot chooses straight ahead.

### 4. Check the signal and pick a speed

One quick flash should not make us chase a ball. We wait for **three scans that agree on direction**, or **two matching strong scans**. Once locked on, two matching scans can change direction. A missed scan stops the wheels. If the same direction returns on the next scan, we can follow it again right away.

| IR code | Move |
|---|---|
| 1 or 9 | Slide left or right. |
| 3 or 7 | Go forward and left or forward and right. |
| 5 | Go straight ahead. |
| 0 | No confirmed target. Start or continue searching. |

We smooth the signal so one bright flash has less effect. The new score gets one vote and the old average gets three. The score tells us how strong the flashes are. It cannot tell us the exact distance.

| Smoothed score | Motor setting before steering |
|---|---|
| Below 75 with a confirmed ball | 200 to approach |
| 75 to 159 | 175 for control |
| 160 or more, off centre | 150 to line up |
| 160 or more, centred | 230 to push |

For example, if a strong ball moves from the right to the middle, we finish lining up and then push. There is no separate kick command. Search uses 120 and boundary escape uses 210.

### 5. Search without spinning

1. When the search starts, back up **once for 300 milliseconds**.
2. Pick left or right at random. Slide that way for **350 to 800 milliseconds**.
3. Pick again. Like tossing a coin, we can get the same side twice. Keep checking for the ball and the line.

A confirmed ball on clear ground ends the search. If a line interrupts the search, we resume with a slide. We also skip backing up after escaping a rear line. The rear sensor only sees the floor.

### 6. Keep facing the same way

The wheels have little rollers. The motor drivers can move the wheels at different speeds so we can slide sideways or move diagonally.

Our **PD steering** asks two questions. **P** asks how far we have turned from our aim. **D** asks how fast we are turning. If a bump turns us left, we steer right. As we turn back, the second check helps us slow the turn so we do not swing too far.

For coaches, the starting gains are `KP = 4.5` and `KD = 0.35`. Correction is limited to 95. It switches off when the error is below 0.7 degrees and the turn rate is below 2 degrees per second. Wheel commands scale together if any exceeds 230.

## Questions the judges might ask

**Can it see the goal?** No. We point it at the goal before the countdown ends. The turn sensor helps it remember that direction. If the robot slides across the field, the goal may no longer be straight ahead.

**Can it see a ball directly behind it?** The six sensors face forward. The robot can miss a ball behind it. Searching gives it another chance to see the ball, but it might still miss it.

**Why does it sometimes turn a little if you said it searches without spinning?** It slides to look for the ball. A small turn while moving helps fix a change in the direction it is facing.

**How can we show that the line rule wins?** With an adult helping, use the stand test below. Put the ball in front, then slide a white strip under the front floor sensor. Watch the front reading change to `WHITE` and the wheels switch from forward to backward. Keep fingers away from the wheels.

## Pick a program

Open one file at a time in Arduino IDE. Choose **Arduino Mega 2560** as the board.

| File | What it does |
|---|---|
| [individual.ino](Robot1/individual/individual.ino) | Spins one wheel at a time, both ways. |
| [movement.ino](Robot1/movement/movement.ino) | Drives forward, backward, left and right. |
| [ForwardHold.ino](Robot1/ForwardHold/ForwardHold.ino) | Drives forward automatically using only the turn sensor. See page 7 of the PDF. |
| [final.ino](Robot1/final/final.ino) | Plays soccer. Use this one for the game instructions. |
| [StrafeTest.ino](Robot1/StrafeTest/StrafeTest.ino) | Waits for a number to test sideways movement without sensors. |

**Raise the wheels on a steady stand before uploading.** Keep hands clear. The individual, movement and ForwardHold tests start by themselves and ignore commands.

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

## ForwardHold test

**No commands. No line detection.** This separate sketch starts driving after calibration, including after upload or reset. The letter `s` cannot stop it. Have an adult ready to switch off motor power. Test on a stand first.

1. Use the same four motor connections shown below. The only sensor needed is the MPU6050 at address `0x68`. Connect SDA to Mega D20 and SCL to D21. Use a common ground and the correct supply and logic levels for your board.
2. Install **MPU6050_light** in Arduino IDE. Select Mega 2560 and upload [ForwardHold.ino](Robot1/ForwardHold/ForwardHold.ino) with the wheels raised.
3. Aim the robot and hold it still through startup. It learns what stillness feels like, saves the direction once and gently speeds up over 0.6 seconds.
4. For a floor test, switch off power first. Use a clear open area, point the robot in the chosen direction and power it on. Keep clear of the wheels. If it turns farther away from its aim, cut motor power and check wheel directions and the MPU mounting before testing again.

### Watch ForwardHold in Serial Monitor

Choose the Mega's USB port in Arduino IDE. Open **Serial Monitor at 115200 baud**. Opening it can restart the board, so keep the wheels raised. No typing is needed. Watch for the MPU check, gyro calibration and saved heading. Once driving, the robot prints about four lines per second (every 250 ms).

Example after the speed has built up, with the robot pointing straight ahead

```text
Target=0.00 Yaw=0.00 Error=0.00 Deg/s=0.0 Trim=0 RightPWM=135 LeftPWM=135
```

| Reading | What it tells us |
|---|---|
| `Target` | The heading saved at startup, in degrees. |
| `Yaw` | The current heading measured by the gyro. |
| `Error` | The shortest angle back to the target. |
| `Deg/s` | How fast the robot is turning in degrees per second. |
| `Trim` | How much the code adds to the left motor setting and subtracts from the right. |
| `RightPWM` and `LeftPWM` | The power settings sent to the two sides, not measured wheel speeds. |

**Try the maths.** With a base setting of 135 and a trim of +20, the left side gets 155 and the right gets 115.

**Blank monitor?** Check the USB data cable, selected port, 115200 baud and that you uploaded the updated ForwardHold sketch. If you see `STOPPED: MPU6050 communication error`, the motors have stopped. Switch off power, check address `0x68`, D20, D21, power and ground, then restart. The error repeats every second until reset.

**What I would tell a judge:** “Imagine the robot starts facing a cone. If it turns to the left, the left wheels speed up and the right wheels slow down so it curves back. It remembers which way it was pointing. It cannot see the cone.”

The normal motor setting is 135 out of 255. The code can adjust each side by up to 95. It checks how far the robot has turned and how fast it is turning. This helps it ease off as it comes back. It never commands reverse or sideways movement.

**What it cannot do:** A sideways push can leave the robot on a parallel path. The turn sensor can also drift over time. To set a new heading, switch off, aim again and restart. Upload `final.ino` before playing soccer.

## Get ready for a game

Choose **Arduino Mega 2560** in Arduino IDE. Install **MPU6050_light** in Library Manager. Upload [final.ino](Robot1/final/final.ino) with the wheels raised. Use Serial Monitor at **115200 baud**. Opening the monitor can reset the Mega.

### First time or a new field

1. Aim at the other goal. Put all four floor sensors over clean green at their normal height. Keep the ball off or covered and the robot still. The MPU6050 learns what standing still feels like. Each ball sensor takes 32 background readings. Flash mode uses changes in light.
2. With no saved green settings, the robot waits. If changing fields, send **s** to stop before teaching the new green. Keep the wheels clear during setup.
3. Send **g** once. Keep still while each floor sensor takes 24 readings. Green must be stronger than red and blue. The robot saves the ranges in EEPROM, a memory that works without power. There is no white calibration step.
4. Look for `Green stored in EEPROM.` The robot checks the floor and starts automatically. Turn the ball on after IR calibration. **Do not wait for another start command.**

### Next game on the same field

Aim first and turn on the power switch. Leave the robot still during startup. The Mega loads the saved ranges and checks all four sensors. It needs three fresh rounds of green within two seconds. The floor must stay green during the three-second countdown. At `AUTO`, it locks its aim and starts playing. **No g or a is needed when those checks pass.**

| Letter | When to use it |
|---|---|
| **s** | Stop or cancel the countdown. It stays stopped until a retry, new calibration or reset. |
| **a** | Retry the green check after a stop or blocked start. This cannot skip the check. |
| **g** | Learn a new field or lighting condition. A successful calibration starts the checks automatically. |

If startup is blocked, check the floor and sensor height. Send **a** to retry or **g** to relearn the surface. If you stopped during calibration, repeat **g**. If saving fails, the new ranges work only until power is lost. A restart may load older settings.

The sketch reserves the last 128 bytes of Mega EEPROM for two copies with a checksum. It tries the newest valid copy first. The heading and ball readings are measured again at each startup.

## Check the sensors before a match

### Read the floor sensor IDs

See page 8 of the guide. Keep the wheels raised. To test with motors off, set `ENABLE_MOTORS = false` in `final.ino` and upload. Restore `true` and upload again before playing.

At **115200 baud**, look for the channel and chip ID followed by `READY` for each sensor. A scanner can find a device at address `0x39` even when the sketch cannot read its ID. The program now accepts **0xA8** as well as **0xAB**, **0x9E** and **0x9C** on any channel.

| Position | TCA channel | Example message |
|---|---|---|
| Front | 1 | `FRONT CH1 ID: 0xAB` |
| Back | 7 | `BACK CH7 ID: 0xAB` |
| Left | 3 | `LEFT CH3 ID: 0xA8` |
| Right | 0 | `RIGHT CH0 ID: 0xA8` |

- **TCA ERROR** means the channel could not be selected.
- **ID READ FAILED** means the chip ID could not be read.
- **ID ERROR** means the number printed above it is outside the accepted list.

Switch off power before checking wires. Match each physical socket to the table. An ID alone cannot tell you which side the sensor faces. After changing channels, repeat green calibration with **g**.

### Test the positions

Ask an adult to help. Secure the robot on a stand so the wheels can spin freely. Keep the floor sensors close to a green sample at their usual height. Let the robot start on saved green or send **g** if needed. Watch Serial Monitor while the robot is in `AUTO`.

| Try this | What to look for |
|---|---|
| Slide a white strip under one floor sensor at a time, away from the wheels. | The matching name changes from `GREEN` to `WHITE`. Remove the strip and check it goes back to `GREEN`. Try all four. Repeat with red and blue strips. |
| With all four sensors over green, turn the ball off. | Look for `IR:0`. It means the robot cannot see the ball. |
| Turn the ball on and move it from left to right across the front. | Watch the six numbers after `Last IR strengths A0-A5`. The biggest numbers should move from the A0 end toward A5. A ball straight ahead should give `IR:5`. |

Send **s** before taking the robot off the stand.

### Coach check

In Serial Monitor, `Peak` is the latest ball signal, `Avg` is the smoothed score, and `AttackPWM` is the chosen attack setting before steering. Check `IR_MEDIUM` (75) and `IR_STRONG` (160) against your ball and lighting. These are starting values.

Each sensor compares red and blue with green. `RG` is red × 1,000 divided by green. `BG` uses blue instead of red. The code adds `GREEN_MARGIN = 100` to each highest score from the 24 samples. For example, if the highest RG was 510, the limit is 610. There is no lower cutoff. Green must still beat both red and blue. Test several green spots and the real white line because different surfaces can look alike to the sensors.

### If something goes wrong

- **Not green** — Move the named sensor onto green. Check for dirt or shadows. Send **g** again.
- **Green timeout** — The robot could not finish in five seconds. Stop, turn off power and check the sensor wires and channel numbers below.
- **MPU6050 FAILED or COLOR INIT FAILED** — Turn off power. Ask an adult to check the wires. Restart after fixing them.
- **The robot sees a ball when there is none** — Check for bright lights. Compare the six numbers with the ball off and on. The current cutoff is **30**. If needed, ask a coach to set `IR_THRESHOLD` above the ball-off numbers and below the strongest ball-on reading at the distance you want. If the numbers overlap, check the sensors and lighting first. Upload the changed sketch and repeat calibration.

## Wiring guide for a coach or adult

Switch off power before changing wires. The pin numbers come from the code. The motor board layout, power supply and example IR circuit are suggestions. Check the actual parts before connecting them.

### Wheels • Robot 1

D means a digital pin on the Mega. Each pair controls one wheel. On both L298N boards, fit the ENA and ENB jumpers to enable the motors. Check wheel direction with the individual test.

```mermaid
flowchart LR
 M[Mega 2560] -->|D4 / D5| RA[Right L298N • IN1 / IN2]
 M -->|D3 / D2| RB[Right L298N • IN3 / IN4]
 M -->|D9 / D8| LA[Left L298N • IN1 / IN2]
 M -->|D11 / D10| LB[Left L298N • IN3 / IN4]
 RA -->|OUT1 / OUT2| FR[Front right]
 RB -->|OUT3 / OUT4| BR[Back right]
 LA -->|OUT1 / OUT2| FL[Front left]
 LB -->|OUT3 / OUT4| BL[Back left]
```

### Turn sensor and floor sensors • soccer program

The TCA9548A is a switch. It lets the Mega talk to one floor sensor at a time. Match each SD data wire with the SC clock wire of the same number. Front uses 1, back uses 7, left uses 3 and right uses 0.

```mermaid
flowchart LR
 M[Mega D20 SDA / D21 SCL] --- V[Bidirectional I2C level shifting as needed]
 V --- I[MPU6050 SDA / SCL • 0x68]
 V --- T[TCA9548A SDA / SCL • 0x70]
 T ---|SD1 / SC1| F[Front APDS9960]
 T ---|SD7 / SC7| B[Back APDS9960]
 T ---|SD3 / SC3| L[Left APDS9960]
 T ---|SD0 / SC0| R[Right APDS9960]
```

Set the TCA address pins and MPU6050 AD0 low. Check the voltage and pull-up resistors on each board. Use a level shifter where the signal voltages differ.

### Ball sensors • soccer program

Stand behind the robot and look toward the other goal. A0 is on your left and A5 is on your right.

```mermaid
flowchart LR
 A[Far left] --> A0[Mega A0]
 B[Left] --> A1[Mega A1]
 C[Centre left] --> A2[Mega A2]
 D[Centre right] --> A3[Mega A3]
 E[Right] --> A4[Mega A4]
 F[Far right] --> A5[Mega A5]
```

For a bare photodiode, repeat this example once per sensor. K means cathode and A means anode. Ax means one pin from A0 to A5. Choose the resistor for the diode and flash speed. A weak signal may need an amplifier. For a module with an analog output, check its voltage before connecting it to the Mega.

```text
Compatible bias supply (+)
          |
    K  photodiode
    A     |
          +------ Mega Ax
          |
      Load resistor
          |
         GND
```

### Power

```text
Battery + --- fuse --- switch ---+--- Right driver motor supply
                                 +--- Left driver motor supply
                                 +--- Regulators matched to hardware
                                       |--- Mega power input
                                       |--- Sensor and IR supply rails
                                       +--- Driver logic if externally powered
Battery - --- common ground --------- Mega, drivers, sensors and IR circuits
```

Check battery voltage, motor current and regulator jumpers. Use a shared ground. Keep motor power off the Mega's supply and keep separate regulator outputs apart.
