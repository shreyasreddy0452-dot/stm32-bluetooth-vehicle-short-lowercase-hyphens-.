# STM32F407 Bluetooth-Controlled Vehicle Platform

Bare-metal, register-level firmware for an STM32F407 that drives a two-motor vehicle over Bluetooth (HC-06). It adds an accelerometer-based rough-surface slowdown, automatic headlight control, an I2C LCD status display, UART telemetry and a watchdog. No HAL or vendor driver libraries are used. Every peripheral is configured by writing registers directly.

## Demo

in my linked in please go through it 

## Features
- **Bluetooth control:** forward, backward, left, right and stop commands from a phone terminal app via an HC-06 module (UART, 9600 baud).
- **Power on/off command:** commands are ignored until power is on, and power-off stops the vehicle immediately.
- **Smooth motor control:** PWM speed (TIM2, 1 kHz) with step ramp-up and ramp-down. Direction only changes when speed reaches zero, which protects the motor driver.
- **Pivot turns:** left and right turns spin the two sides in opposite directions.
- **Turn indicators:** LEDs blink while a left or right turn is requested.
- **Automatic headlight:** an LDR on the ADC turns the headlight LED on in the dark while the vehicle is powered.
- **Rough-surface slowdown:** the accelerometer magnitude is compared with a calibrated at-rest value. After 3 consecutive rough samples the speed drops to a slow limit, and it recovers the same way.
- **Accelerometer auto-detection:** supports LIS302DL and LIS3DSH, identified by the WHO_AM_I register. If neither responds the system continues without it and the LCD shows "Accel error".
- **20x4 I2C LCD:** shows the power state, current direction, acceleration magnitude and warning status.
- **UART telemetry:** X, Y, Z, magnitude and worst-case loop time, sent every 500 ms.
- **Watchdog:** the independent watchdog (about 2 s) resets the MCU if the main loop hangs, and a watchdog reset is reported on the LCD at startup.
- **Non-blocking design:** a cooperative scheduler on a 1 ms SysTick, an interrupt-driven UART receive ring buffer, and timeouts on SPI, I2C and ADC waits.

## Hardware

| Component | Role | Interface |
|---|---|---|
| STM32F407 board [FILL: exact board name] | Main controller | n/a |
| HC-06 Bluetooth module | Wireless command link | UART (USART2) |
| L298N motor driver | Drives two DC motors | GPIO + PWM |
| 2 DC motors and chassis | Vehicle | n/a |
| Accelerometer (LIS302DL or LIS3DSH) | Rough-surface detection | SPI1 |
| 20x4 LCD with PCF8574 I2C backpack (address 0x27) | Status display | I2C1 |
| LDR with divider | Ambient light | ADC1 channel 4 |
| 3 LEDs | Right indicator, left indicator, headlight | GPIO |
| [FILL: power supply and battery details] | n/a | n/a |

## Pin connections

| Signal | Pin | Peripheral |
|---|---|---|
| HC-06 TX to MCU | PA3 | USART2 RX |
| HC-06 RX from MCU | PA2 | USART2 TX |
| HC-06 STATE (optional) | PB12 | GPIO input |
| Left motor PWM (ENA) | PA0 | TIM2 CH1 |
| Right motor PWM (ENB) | PA1 | TIM2 CH2 |
| Left motor direction (IN1, IN2) | PB0, PB1 | GPIO |
| Right motor direction (IN3, IN4) | PB10, PB11 | GPIO |
| LDR | PA4 | ADC1 channel 4 |
| Accelerometer SCK, MISO, MOSI | PA5, PA6, PA7 | SPI1 |
| Accelerometer chip select | PE3 | GPIO |
| LCD SCL, SDA | PB6, PB7 | I2C1 |
| Right indicator, left indicator, headlight | PD12, PD13, PD14 | GPIO |

[FILL: confirm the L298N input names (IN1 to IN4, ENA, ENB) match your wiring.]

## Block diagram

```
 Phone (Bluetooth terminal)
          |
       HC-06 --UART2--> +---------------------------+ --PWM (TIM2)---> L298N --> Motors
                        |       STM32F407           | --GPIO---------> L298N direction pins
 LDR ------ADC1-------> |                           | --GPIO---------> Indicator + headlight LEDs
 Accelerometer --SPI1-> |  main loop + SysTick      | --I2C1---------> 20x4 LCD
                        +---------------------------+ --UART2 TX-----> Telemetry to phone
                                     |
                              Watchdog (IWDG)
```

[FILL: replace with a proper block diagram and wiring diagram image in `docs/`.]

## Commands

| Character | Action |
|---|---|
| `S` | Power on |
| `d` | Power off, with immediate stop |
| `2` | Forward |
| `4` | Backward |
| `1` | Right (pivot turn) |
| `3` | Left (pivot turn) |
| `0` | Stop (ramps down) |

Movement commands are ignored while power is off.

## How it works

**Main loop:** `main()` initialises the system, detects the accelerometer and calibrates its at-rest magnitude (the board must be still at power-up). It then starts the watchdog and runs a loop that handles received commands, runs periodic tasks based on the 1 ms `system_ms` counter, services the LCD and UART one step at a time, and refreshes the watchdog.

| Task | Period |
|---|---|
| Motor update (ramp and direction) | 50 ms |
| Sensor update (LDR and accelerometer) | 50 ms |
| Turn indicator blink | 250 ms |
| LCD text refresh | 300 ms |
| Telemetry line | 500 ms |

**Receiving commands:** the USART2 interrupt stores each received byte in a 64-byte ring buffer. The main loop reads from it, so no command is lost while the loop is busy.

**Motor control:** a command sets a requested direction. `UpdateMotor()` ramps the speed in steps of 5% down to zero before changing direction, then ramps back up to the target. The target is 60% normally and 20% when the rough-surface warning is active.

**Rough-surface detection:** the 3-axis reading is converted to a magnitude with an integer square root. If it differs from the calibrated at-rest value by more than a tolerance, a rough sample is counted. The warning only changes state after 3 consecutive samples, which filters out noise.

**Display and telemetry:** the LCD text is composed separately from its I2C transfer, and one character is sent per loop pass so the loop never stalls. UART transmit is similarly one character at a time with a transmit-ready check.

**Safety:** the independent watchdog is frozen while debugging. The code includes a link-state failsafe (stop when HC-06 STATE goes low), but it is **disabled by default** (`USE_LINK_STATE 0`) and only works once STATE is wired to PB12.

## Software and tools
- Language: C (register-level, no HAL)
- MCU: STM32F407, using the 16 MHz internal HSI oscillator
- IDE and toolchain: [FILL]
- Debug and flash: [FILL: ST-Link or other]
- Phone app used for testing: [FILL: Bluetooth terminal app name]

## Repository structure

```
stm32-bluetooth-vehicle/
├── inc/
│   └── header.h      register definitions, pin map, function prototypes
├── src/
│   ├── main.c        application logic and main loop
│   └── driver.c      peripheral drivers (UART, PWM, ADC, SPI, I2C, LCD, watchdog)
├── docs/             [FILL: diagrams, photos]
└── README.md
```

## Build and flash
[FILL: once the startup file and linker script are added, describe how to open or build the project, the toolchain and the flash steps.]

## Testing and results
Tested on hardware: [FILL: list only what you actually tested]
- [ ] Each command moves the vehicle as expected
- [ ] Power-off stops the vehicle immediately
- [ ] Speed ramps smoothly and direction changes only at zero speed
- [ ] Headlight turns on in the dark and off in light
- [ ] Rough surface triggers the slowdown and "SLOW DOWN" on the LCD
- [ ] Telemetry appears in the phone terminal
- [ ] Watchdog reset recovers the system

Measured worst-case loop time: [FILL: from the `loop=` value in telemetry] µs

## Known limitations
- The link-state failsafe is optional and disabled by default.
- The accelerometer threshold and LDR threshold are tuned values for my hardware and sensor, not calibrated units.
- A stop command (`0`) ramps down over a fraction of a second. Only `d` stops immediately.
- The accelerometer is read using the high byte of each axis only.

## Possible improvements
[FILL: only features you actually plan, for example a PID speed loop, an obstacle sensor, or a mobile app.]

## Author
Shreyas Reddy: Embedded Systems and Firmware Engineer
[LinkedIn](https://linkedin.com/in/shreyas-reddy0452) · shreyasreddy0452@gmail.com
