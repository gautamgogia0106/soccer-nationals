# RoboCup Nationals | Our soccer robot

[Download the seven-page student guide (PDF)](Soccer-Nationals.pdf) · [ForwardHold test](#forwardhold-test)

Our robot looks for a ball using six sensors across its front. Four floor sensors check for the green we taught them. **Only a match counts as playable ground.** The screen calls everything else `WHITE`, even a red or blue strip.

**Calibration means teaching the robot what to expect.** Before a game, we show it what standing still feels like, what the green floor looks like and which way to face.

## What I would tell the judges

> Our robot is a soccer attacker. Before the game, we point it at the other goal and teach it what the green field looks like. Then an Arduino Mega makes the driving decisions.
>
> These six sensors across the front look for flashes of invisible light from the ball. If the ball is a little to the right, the robot moves forward and right. When the ball is straight ahead, it drives faster to push it.
>
> Watch what happens if the ball is ahead but the front floor sensor sees white. We treat any colour outside our green range like a white line. The robot backs away, even though that takes it away from the ball. We put the line check first in our code because we want to stay on the field.
>
> If we lose the ball, the robot pauses, backs up and slides from side to side. It can search without spinning because the wheels have little rollers. A turn sensor helps the robot keep facing the way we aimed it.

**Try pointing to each part as you speak.** Start with the six front sensors, then show a floor sensor, a wheel and the turn sensor.

## How final.ino works, step by step

Open [final.ino](final/final.ino) to follow along. The words in grey are names you can search for in the code.

### 1. Get ready once, then keep checking

`setup()` runs once when we switch on or reset the robot. It stops the wheels, checks the sensors and starts calibration. We send **g** to teach it green. We aim it and send **a**. At the end of the three-second countdown, it remembers which way it is facing.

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

**How does the robot recognise green?** Each sensor learns its own range for red compared with green and blue compared with green. Green must be stronger than both other colours, and both comparisons must fit the learned ranges. If either test fails, `detectWhite()` reports a boundary. It does not need to name the colour.

`avoidBoundary()` chooses a way out.

| Which sensors see a boundary? | Which way do we go? |
|---|---|
| Front or back | Back up or go forward, away from the line. |
| Left or right | Slide to the other side. |
| Two sides that meet at a corner | Move diagonally away. Front and left together mean back and right. |
| Two opposite sides | Stop. The two directions disagree. |

**Why remember a corner?** Imagine the front sensor sees a line, then the left sensor sees it too. The robot backs up and slides right. Even if the front sensor sees green first, the robot keeps both directions in memory. If a new reading points the opposite way from a remembered edge, the robot stops while the readings disagree.

**How does it return to play?**

1. All four sensors must report green in **three fresh rounds**. Each sensor waits at least 32 milliseconds between counted readings. A new boundary restarts the count.
2. After the third round, the robot continues its escape for **250 milliseconds**.
3. For the next **400 milliseconds**, it blocks moves back toward the remembered edges. After a front escape, a forward-right command becomes a slide to the right. A straight forward command makes it wait. A new boundary still comes first.

### 3. Find the ball with six sensors

`readBallDirection()` reads each front sensor 10 times. It takes the biggest reading and subtracts the smallest. This tells us how much the light changed.

**Try the maths.** If a sensor reads as low as 100 and as high as 180, its score is 80. If every score is below 30, the robot says it cannot see the ball.

The robot picks the strongest sensor and checks its closest neighbours. Scores below 30 do not count. A stronger score gets a bigger vote. For example, if the two middle sensors both score 80 and the others score 10, the middle votes balance. The robot chooses straight ahead.

### 4. Pick a move

`attackerLogic()` turns the answer into a wheel command. The number after `IR` in Serial Monitor is a direction code. It does not tell us the distance to the ball.

| IR number | Where the ball seems to be | Robot move | Motor setting |
|---|---|---|---|
| 1 | Far left | Slide left | 185 |
| 3 | A little left | Forward and left | 165 |
| 5 | Straight ahead | Drive forward to push | 220 |
| 7 | A little right | Forward and right | 165 |
| 9 | Far right | Slide right | 185 |
| 0 | Out of sight | Search | 120 while moving |

These numbers tell the motors how hard to work. The line escape setting is 210. The robot pushes the ball by driving into it. This program has no separate kick command.

### 5. Search without spinning

`searchForBall()` uses a clock. The robot keeps checking for the line and the ball while the clock runs.

1. **Wait 0.3 seconds.** The ball might appear again.
2. **Back up for 0.7 seconds.** This can bring a ball beside the robot back into view.
3. **Slide for 0.8 seconds** toward the last side where the ball was seen. If there is no side to remember, start left.
4. **Slide the other way for 1.6 seconds.** Keep changing sides every 1.6 seconds until the ball is found or a higher rule takes over.

After a line escape, the robot skips the backward step. If it saw a line on the left, it starts the sideways search to the right, and vice versa. When it spots the ball again on clear ground, it goes back to chasing it.

### 6. Make four wheels work together

`moveRobot()` gives each wheel its own speed and direction. The Arduino sends these instructions to motor drivers. The drivers supply power to the motors. The little rollers on the omni wheels let the robot slide sideways. To go diagonally, the code mixes forward and sideways movement.

`getCorrection()` uses the MPU6050 turn sensor. Imagine we aimed straight ahead and a bump turned us 4 degrees. The code asks for a small turn back as we drive. It ignores tiny changes under 1.5 degrees. A bigger turn gets a stronger correction, up to a limit. If any wheel command goes above 230 in either direction, the code scales all four down together.

## Questions the judges might ask

**Can it see the goal?** No. We point it at the goal before the countdown ends. The turn sensor helps it remember that direction. If the robot slides across the field, the goal may no longer be straight ahead.

**Can it see a ball directly behind it?** The six sensors face forward. The robot can miss a ball behind it. Searching gives it another chance to see the ball, but it might still miss it.

**Why does it sometimes turn a little if you said it searches without spinning?** It slides to look for the ball. A small turn while moving helps fix a change in the direction it is facing.

**How can we show that the line rule wins?** With an adult helping, use the stand test below. Put the ball in front, then slide a white strip under the front floor sensor. Watch the front reading change to `WHITE` and the wheels switch from forward to backward. Keep fingers away from the wheels.

## Pick a program

Open one file at a time in Arduino IDE. Choose **Arduino Mega 2560** as the board.

| File | What it does |
|---|---|
| [individual.ino](individual/individual.ino) | Spins one wheel at a time, both ways. |
| [movement.ino](movement/movement.ino) | Drives forward, backward, left and right. |
| [ForwardHold.ino](ForwardHold/ForwardHold.ino) | Drives forward automatically using only the turn sensor. See page 7 of the PDF. |
| [final.ino](final/final.ino) | Plays soccer. Use this one for the game instructions. |

**All three test programs start automatically.** Put the robot on a steady stand with the wheels off the ground before uploading a test. Keep hands away from the wheels. The letter commands only work in `final.ino`.

## ForwardHold test

**No commands. No line detection.** This separate sketch starts driving after calibration, including after upload or reset. The letter `s` cannot stop it. Have an adult ready to switch off motor power. Test on a stand first.

1. Use the same four motor connections shown below. The only sensor needed is the MPU6050 at address `0x68`. Connect SDA to Mega D20 and SCL to D21. Use a common ground and the correct supply and logic levels for your board.
2. Install **MPU6050_light** in Arduino IDE. Select Mega 2560 and upload [ForwardHold.ino](ForwardHold/ForwardHold.ino) with the wheels raised.
3. Aim the robot and hold it still through startup. It learns what stillness feels like, saves the direction once and gently speeds up over 0.6 seconds.
4. For a floor test, switch off power first. Use a clear open area, point the robot in the chosen direction and power it on. Keep clear of the wheels. If it turns farther away from its aim, cut motor power and check wheel directions and the MPU mounting before testing again.

**What I would tell a judge:** “Imagine the robot starts facing a cone. If it turns to the left, the left wheels speed up and the right wheels slow down so it curves back. It remembers which way it was pointing. It cannot see the cone.”

The normal motor setting is 135 out of 255. The code can adjust each side by up to 95. It checks how far the robot has turned and how fast it is turning. This helps it ease off as it comes back. It never commands reverse or sideways movement.

**What it cannot do:** A sideways push can leave the robot on a parallel path. The turn sensor can also drift over time. To set a new heading, switch off, aim again and restart. Upload `final.ino` before playing soccer.

## Get ready for a game

Install **MPU6050_light** in the Arduino IDE Library Manager. Turn the ball off. Put the robot on a flat green part of the field. Upload `final.ino` and open **Serial Monitor**. Set its speed to **115200 baud**.

To send a command, type one letter and press Enter.

| Letter | What happens |
|---|---|
| **g** | Stop and learn the green floor. |
| **a** | Start playing after three seconds. |
| **s** | Stop the robot or cancel the countdown. |

### 1. Let the robot learn what still feels like

When you see `Calibrating MPU6050...`, leave the robot flat and still. The MPU6050 is the sensor that tells the robot when it turns. Moving it now can make it think it is turning later. If you bump it, press Reset and start again.

### 2. Keep the ball off

The six front sensors look for invisible light called infrared, or IR. The robot takes 32 readings from each sensor with the ball off. Wait for `IR calibration done` and then `STOPPED`. You do not need to type anything yet.

The ball flashes its light. This program measures how much the light changes. The startup readings are saved for steady light mode. They do **not** set the flash level needed to spot the ball.

### 3. Teach the robot green with **g**

1. Check that **all four** floor sensors are over green. Check the front, back, left and right. Avoid white lines and shadows.
2. Send **g** once. Keep the robot still while it says `Sampling green. Keep still.`
3. Each sensor takes 24 readings. The robot compares red and blue light with green light. It saves the lowest and highest values for each comparison. Green must be the strongest colour during calibration.
4. Wait for `Green ready. Stopped. Send a to start.` The robot stays still.

There is **no separate white calibration command**. Never put the robot on a white line to teach it green. Test the line sensors using the checks below.

### 4. Aim and start with **a**

Point the front at the other team's goal. Turn the ball on. Make sure the path is clear. Send **a** and leave the robot facing the goal. At the end of three seconds, it remembers that direction and shows `AUTO`.

**The robot can move even when it cannot see the ball.** It may back up and slide sideways to search. Send **s** to stop. After a normal stop, you can aim again and send **a**. If you stopped during green calibration, repeat **g** first.

### 5. Know when to start over

- **New floor or different lighting?** Stop and send **g** again on green.
- **Reset or power turned off?** Repeat steps 1–4. The robot forgets its settings.
- **Need to repeat the stillness or ball check?** Turn off the ball, press Reset and repeat steps 1–4.

## Check the sensors before a match

Ask an adult to help. Secure the robot on a stand so the wheels can spin freely. Keep the floor sensors close to a green sample at their usual height. Use **g**, then **a**. Watch Serial Monitor while the robot is in `AUTO`.

| Try this | What to look for |
|---|---|
| Slide a white strip under one floor sensor at a time, away from the wheels. | The matching name changes from `GREEN` to `WHITE`. Remove the strip and check it goes back to `GREEN`. Try all four. Repeat with red and blue strips. |
| With all four sensors over green, turn the ball off. | Look for `IR:0`. It means the robot cannot see the ball. |
| Turn the ball on and move it from left to right across the front. | Watch the six numbers after `Last IR strengths A0-A5`. The biggest numbers should move from the A0 end toward A5. A ball straight ahead should give `IR:5`. |

Send **s** before taking the robot off the stand.

### Coach check

The code multiplies each colour ratio by 1,000. `GREEN_MARGIN = 60` adds 60 units at each end of the measured range. If green triggers an escape, first repeat **g** under match lighting. A larger margin accepts more shades. A smaller one rejects more shades. Test several parts of the field, the white line and coloured samples before playing. Similar sensor readings can make different surfaces look alike.

### If something goes wrong

- **Not green** — Move the named sensor onto green. Check for dirt or shadows. Send **g** again.
- **Green timeout** — The robot could not finish in five seconds. Stop, turn off power and check the sensor wires and channel numbers below.
- **MPU6050 FAILED or COLOR INIT FAILED** — Turn off power. Ask an adult to check the wires. Restart after fixing them.
- **The robot sees a ball when there is none** — Check for bright lights. Compare the six numbers with the ball off and on. The current cutoff is **30**. If needed, ask a coach to set `IR_THRESHOLD` above the ball-off numbers and below the strongest ball-on reading at the distance you want. If the numbers overlap, check the sensors and lighting first. Upload the changed sketch and repeat calibration.

## Wiring guide for a coach or adult

Switch off power before changing wires. The pin numbers come from the code. The motor board layout, power supply and example IR circuit are suggestions. Check the actual parts before connecting them.

### Wheels • all four programs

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

The TCA9548A is a switch. It lets the Mega talk to one floor sensor at a time. Match each SD data wire with the SC clock wire of the same number. Front uses 7, back uses 0, left uses 2 and right uses 1.

```mermaid
flowchart LR
 M[Mega D20 SDA / D21 SCL] --- V[Bidirectional I2C level shifting as needed]
 V --- I[MPU6050 SDA / SCL • 0x68]
 V --- T[TCA9548A SDA / SCL • 0x70]
 T ---|SD7 / SC7| F[Front APDS9960]
 T ---|SD0 / SC0| B[Back APDS9960]
 T ---|SD2 / SC2| L[Left APDS9960]
 T ---|SD1 / SC1| R[Right APDS9960]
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
