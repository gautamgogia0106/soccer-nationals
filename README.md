# RoboCup Nationals | Our soccer robot

Our robot looks for a ball using six sensors across its front. Four more sensors look down for white lines. When the robot sees a line, it tries to move back onto the green field.

**Calibration means teaching the robot what to expect.** Before a game, we show it what standing still feels like, what the green floor looks like and which way to face.

## Pick a program

Open one file at a time in Arduino IDE. Choose **Arduino Mega 2560** as the board.

| File | What it does |
|---|---|
| [individual.ino](individual/individual.ino) | Spins one wheel at a time, both ways. |
| [movement.ino](movement/movement.ino) | Drives forward, backward, left and right. |
| [final.ino](final/final.ino) | Plays soccer. Use this one for the steps below. |

**Both wheel tests start by themselves and repeat.** Put the robot on a steady stand with the wheels off the ground before uploading a test. Keep hands away from the wheels. The letter commands only work in `final.ino`.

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
3. Each sensor takes 24 readings. The robot compares red and blue light with green light. It uses those numbers to help tell green grass from a white line.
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
| Slide a white strip under one floor sensor at a time, away from the wheels. | The matching name changes from `GREEN` to `WHITE`. Remove the strip and check it goes back to `GREEN`. Try all four. |
| With all four sensors over green, turn the ball off. | Look for `IR:0`. It means the robot cannot see the ball. |
| Turn the ball on and move it from left to right across the front. | Watch the six numbers after `Last IR strengths A0-A5`. The biggest numbers should move from the A0 end toward A5. A ball straight ahead should give `IR:5`. |

Send **s** before taking the robot off the stand.

### If something goes wrong

- **Invalid or white** — Move the named sensor onto green. Check for dirt or shadows. Send **g** again.
- **Green timeout** — The robot could not finish in five seconds. Stop, turn off power and check the sensor wires and channel numbers below.
- **MPU6050 FAILED or COLOR INIT FAILED** — Turn off power. Ask an adult to check the wires. Restart after fixing them.
- **The robot sees a ball when there is none** — Check for bright lights. Compare the six numbers with the ball off and on. The current cutoff is **30**. If needed, ask a coach to set `IR_THRESHOLD` above the ball-off numbers and below the strongest ball-on reading at the distance you want. If the numbers overlap, check the sensors and lighting first. Upload the changed sketch and repeat calibration.

## Wiring guide for a coach or adult

Switch off power before changing wires. The pin numbers come from the code. The motor board layout, power supply and example IR circuit are suggestions. Check the actual parts before connecting them.

### Wheels • all three programs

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
