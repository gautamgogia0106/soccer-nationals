# RoboCup Nationals • Soccer robot

Arduino Mega 2560 • Four omni wheels • Six front IR photodiodes

## Sketches

Open one sketch at a time. Select Mega 2560 and use 115200 baud. Raise the wheels before uploading either test. Both run automatically and repeat.

| Sketch | Behaviour |
|---|---|
| [individual](individual/individual.ino) | Checks front right, back right, back left and front left in both directions. |
| [movement](movement/movement.ino) | Runs forward, backward, left and right for three seconds each with stops between moves. |
| [final](final/final.ino) | Tracks the ball, holds heading and avoids white lines. Install MPU6050_light in Library Manager. |

Keep the robot still with the ball off during startup. On green, send **g** and wait for calibration. Switch on the ball and send **a** to start after three seconds. Send **s** to stop. Calibrate again after reset.

## Motor wiring for all three sketches

One suggested layout uses two dual-channel L298N boards. The pin pairs come from the sketches. Board grouping and output polarity are installation choices. Enable both channels on each board with ENA and ENB jumpers. Verify wheel directions with the individual test.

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

## Heading and boundary sensors • final only

Each pair below is SDA followed by SCL. Set the TCA9548A address straps low. The four APDS9960 boards share address 0x39 on separate buses. The MPU6050 uses AD0 low.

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

Check pull-ups and voltage compatibility on each bus. Use appropriate logic levels for the actual breakouts.

## Front photodiodes • final only

Viewed from behind the robot facing the opponent. Each input needs its own receiver circuit. The sketch samples pulse amplitude. Verify the signal with the ball off and on before tuning IR_THRESHOLD.

```mermaid
flowchart LR
 A[Far left] --> A0[Mega A0]
 B[Left] --> A1[Mega A1]
 C[Centre left] --> A2[Mega A2]
 D[Centre right] --> A3[Mega A3]
 E[Right] --> A4[Mega A4]
 F[Far right] --> A5[Mega A5]
```

Example for a bare reverse-biased photodiode, repeated six times. Choose the load from the diode response and required bandwidth. A weak signal may need an amplifier. For conditioned modules use the analog output directly within the Mega ADC range.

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

## Power distribution

```text
Battery + --- fuse --- switch ---+--- Right driver motor supply
                                 +--- Left driver motor supply
                                 +--- Regulators matched to hardware
                                       |--- Mega power input
                                       |--- Sensor and IR supply rails
                                       +--- Driver logic if externally powered
Battery - --- common ground --------- Mega, drivers, sensors and IR circuits
```

Confirm supply ratings, driver regulator jumpers, photodiode polarity and sensor board versions before powering up. Keep motor current off the Mega supply. Avoid connecting two regulator outputs together. These diagrams describe the code and a proposed installation. Physical wiring has not been verified.

