# Code

This is the FocusDesk firmware for the **Seeed XIAO ESP32-C6**, written in C++ with the Arduino core for ESP32 (3.x).

## What's in this folder

- `focusdesk/focusdesk.ino` has `setup()` and `loop()`, which read the inputs, run the timer and update the outputs every loop. It also has the Serial Monitor log, plus the optional knob start lock and filming pause.
- `focusdesk/config.h` keeps every pin and setting in one place, like the test mode switch, timer lengths, sensor range and LED brightness. It's normally the only file that needs editing.
- `focusdesk/focus_timer.h` is the timer state machine (idle, focus, break, paused). It handles rounds, the long break, skip and reset.
- `focusdesk/inputs.h` reads the rotary encoder with interrupts, debounces the buttons with short and long presses, and reads the HC-SR04 sensor with an interrupt so `loop()` never freezes.
- `focusdesk/presence_logic.h` decides whether someone is at the desk from the distance readings. 
- `focusdesk/outputs.h` controls the LED ring arc, the TM1637 minutes-and-seconds display, and the non-blocking buzzer tunes.
- `focusdesk/sync.h` is the event queue for the Wi-Fi sync stretch goal. Events print as JSON in the Serial Monitor, but the actual Wi-Fi send (`sendOne()`) isn't written.
- `test/focus_timer_test.cpp` has the laptop tests for the timer and presence logic.
- `wokwi/diagram.json` and `wokwi/libraries.txt` are the Wokwi simulation circuit, HC-SR04 version. It uses the same 7 code files as `focusdesk/`.
- `tinkercad/focusdesk-tinkercad.ino` is the Tinkercad stand-in sketch for an Arduino Uno.

## How to upload

1. The code needs Arduino IDE 2.
2. The **esp32** board package by Espressif (3.x) comes from the Boards Manager.
3. The **Adafruit NeoPixel** and **TM1637** (by Avishay Orpaz) libraries come from the Library Manager.
4. Opening `focusdesk/focusdesk.ino` opens all 7 files as tabs.
5. Board has to be set to **XIAO_ESP32C6** and **USB CDC On Boot** needs to be set to **Enabled**. That second setting is necessary because D6 and D7 are used by the sensor, so Serial has to go over USB.

## Settings in `config.h`

`FOCUSDESK_TEST_MODE` is set to `0`, which means real minutes and a pause after 60 s away. Setting it to `1` switches to test mode, where 1 focus minute lasts 1 second and it pauses after 10 s away.

`KNOB_START_NEEDS_TURN` is `false` in the final code. When it's `true`, a knob click while idle at the default 25 minutes doesn't start the timer until the knob is turned to a different length.

`DEMO_PAUSE_ROUND_2` is `false` and is only used for testing. When it's `true`, the timer pauses itself 3 s into round 2 for 2 s, then resumes.

`PRESENCE_PAUSES_TIMER` is `true`, so the timer pauses after nobody is seen for the timeout and resumes when someone comes back. It was only set to `false` while debugging.

`PRESENCE_MIN_CM` and `PRESENCE_MAX_CM` are 3 and 150, the distance range that counts as someone being there.

## Pins

- The encoder's A, B and push are on D2, D0 and D1.
- The HC-SR04's TRIG is on D6.
- The HC-SR04's ECHO is on D7, through the 1k/2k divider.
- The LED ring's data line is on D10, through the 74AHCT125.
- The piezo is on D8.
- The display's CLK and DIO are on D9 and D3.
- The SKIP button is on D4 .
- The BREAKS button is on D5.

## To run the laptop tests

```
cd test
g++ -std=c++17 -I../focusdesk focus_timer_test.cpp && ./a.out
```

It should print `focus_timer: all tests passed`.
