# Mini Arcade (Arduino Uno + I2C LCD)

A small interactive menu with four apps, built with an Arduino Uno, a 16x2 I2C LCD, two push buttons and two LEDs.

## Features

| App | What it does |
|---|---|
| Simon Game | LEDs flash a pattern, repeat it with the buttons. Gets faster each level. Best score is saved in EEPROM. |
| Reaction Test | Press a button as soon as both LEDs light up. Shows your time in ms, best time saved in EEPROM. |
| LED Lab | Four LED patterns (Blink, Alternate, Fade, Heartbeat) and three speeds. |
| Stopwatch | Start/stop, lap and reset, with a live display. |

## Components

- Arduino Uno
- 16x2 LCD with I2C backpack (address 0x27)
- 2 push buttons
- 2 LEDs (different colors)
- 2 x 220 ohm resistors
- Breadboard and jumper wires

## Wiring

| Part | Arduino pin |
|---|---|
| LCD VCC | 5V |
| LCD GND | GND |
| LCD SDA | A4 |
| LCD SCL | A5 |
| Button 1 (NEXT) | D2 and GND |
| Button 2 (SELECT) | D3 and GND |
| LED1 (+) via 220 ohm | D4 |
| LED2 (+) via 220 ohm | D5 |
| LED cathodes (-) | GND |

The buttons use the internal pull-up resistors (`INPUT_PULLUP`), so no external resistors are needed for them.

## Controls

- Menu: Button 1 scrolls, Button 2 opens an app.
- Simon: Button 1 matches LED1 and Button 2 matches LED2.
- LED Lab: Button 1 changes the pattern, Button 2 changes the speed.
- Stopwatch: Button 2 starts or stops. Button 1 records a lap while running, or resets when stopped.
- Hold both buttons for about 1 second in any app to go back to the menu.

## Setup

1. Install the Arduino IDE.
2. In Library Manager, install **LiquidCrystal I2C** (by Frank de Brabander).
3. Open `mini_arcade.ino`, select **Arduino UNO** and your COM port, and upload.
4. If the screen stays blank, adjust the blue contrast potentiometer on the LCD backpack.
5. If the address is not 0x27, run an I2C scanner and change `LiquidCrystal_I2C lcd(0x27, 16, 2);`.

## How it works

- Buttons are debounced in software and read once per loop.
- Timing uses `millis()`, so nothing blocks and the LEDs and display stay responsive.
- LED2 is on pin D5, a PWM pin, which allows the fade effect.
- High scores are stored with the EEPROM library.

## Possible improvements

- Add a buzzer for sound effects
- Add more games
- Add a third button
- Add a reset-scores option

## Author

Vedant Jaiswal
