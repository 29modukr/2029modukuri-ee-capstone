# FocusDesk

### A presence-aware Pomodoro desk timer

This is the electrical engineering capstone of **Rohan Modukuri**. FocusDesk runs on an **ESP32-C6**, using the Seeed Studio XIAO ESP32-C6 board.

The code and files are in the [GitHub repository](https://github.com/29modukr/2029modukuri-ee-capstone), and this page is published at [29modukr.github.io/2029modukuri-ee-capstone](https://29modukr.github.io/2029modukuri-ee-capstone/).

![FocusDesk running, with the LED ring lit, 25:00 on the display and the HC-SR04 sensor below](assets/images/build-front-lit.png)

## Contents

1. [Project Overview & Research](#1-project-overview--research)
2. [Hardware & Mechanical Description](#2-hardware--mechanical-description)
3. [Project Management](#3-project-management)
4. [Engineering & Circuitry](#4-engineering--circuitry)
5. [Build Instructions & Replication](#5-build-instructions--replication)
6. [Final Prototype Showcase](#6-final-prototype-showcase)

## 1. Project Overview & Research

### Project Choice

FocusDesk is a desk timer for Pomodoro style studying, where the person at the desk focuses for a set block of time, takes a short break, and repeats. A knob on top sets how long the focus block is and starts the timer. A ring of 24 LEDs counts down as a shrinking arc, and a 4-digit display in the middle of the ring shows exactly how much time is left in minutes and seconds. A buzzer plays a short tune at the end of each focus block and each break, and an ultrasonic sensor on the front checks whether someone is sitting at the desk.

The project solves a persisting dilemma. Apps and notifications pull attention away while studying, and a timer on a phone causes dependency on a major distraction. A phone timer also keeps running if the person gets up and walks away. The goal was a timer that sits on the desk, does not need a phone, and can tell whether someone is really there.

A successful build would do all of these things.

- It runs full focus and break cycles on its own, with repeating rounds and a long break after the last round.
- It shows the time two ways, as a quick glance at the LED arc and as exact minutes and seconds on the display.
- It can be paused, resumed, skipped and reset with the knob and two buttons.
- It uses the sensor to notice when someone is at the desk, and pauses when they leave.
- It resides in a finished 3D-printed case that stands up on its own and doesn't tip over when the controls are pressed.
- As a stretch goal, it sends each session event over Wi-Fi to a web app that tracks focus time.

### Inspiration & Attribution

FocusDesk didn't start from a tutorial or an existing project. It is an original design based on the Pomodoro Technique, which was created by Francesco Cirillo and is all about working in short timed blocks with breaks in between.

After the design was done, a search for similar projects turned up **[A NeoPixel Pomodoro Timer](https://learn.adafruit.com/a-neopixel-pomodoro-timer?view=all) by Dave Astels on the Adafruit Learning System**, published July 2, 2018, as the closest one. It uses an Adafruit ItsyBitsy M0 Express running CircuitPython, a rotary encoder with a push switch to set the work and break times, a 16-LED NeoPixel ring to show the time, a piezo for alerts, and a LiPo battery in a 3D-printed case. It is credited here because it is the closest existing project, and the comparison below shows what's different. None of its code, wiring or CAD was used.

These guides were also a big help.

- The [Adafruit NeoPixel Überguide](https://learn.adafruit.com/adafruit-neopixel-uberguide) from Adafruit explains how to power the LED ring safely, with a big capacitor across the supply, a resistor on the data line, and a level shifter from 3.3 V to 5 V.
- The [Seeed Studio XIAO ESP32-C6 Getting Started](https://wiki.seeedstudio.com/xiao_esp32c6_getting_started/) page from Seeed Studio covers board setup and pin names.
- The [Arduino core for ESP32 documentation](https://docs.espressif.com/projects/arduino-esp32/en/latest/) from Espressif helped with interrupts, pins and Wi-Fi.
- The [HC-SR04 datasheet](https://cdn.sparkfun.com/datasheets/Sensors/Proximity/HCSR04.pdf) explains how the trigger and echo pulses work and why there has to be at least 60 ms between pings.
- The [TM1637 Arduino library](https://github.com/avishorp/TM1637) by Avishay Orpaz drives the 4-digit display.
- The [Adafruit NeoPixel library](https://github.com/adafruit/Adafruit_NeoPixel) from Adafruit drives the LED ring.

### Originality

Compared with the Adafruit NeoPixel Pomodoro Timer (the closest existing project) and with phone timer apps, FocusDesk is different in a few big ways.

- **It knows when someone is there.** An HC-SR04 ultrasonic sensor measures the distance to whoever is at the desk. The timer pauses itself when nobody has been seen for 60 seconds, gives back the time spent away, and resumes when the person sits back down.
- **It has two displays in one.** The LED ring is an arc that can be read at a glance, and the 7-segment display inside it gives the exact time. The ring's color shows the mode (focus, break or paused).
- **It has more controls.** A BREAKS button sets how many rounds come before the long break (1 to 6). A SKIP button skips the current focus or break, and holding it for 0.8 s resets everything.
- **It uses different hardware.** It runs on an ESP32-C6 in C++ (Arduino) instead of an ItsyBitsy M0 in CircuitPython, uses a 24-LED ring plus a separate display, and is powered by USB-C instead of a battery.
- **The enclosure is an original design.** It's a round shape with the controls on top. The digits sit behind a thin layer of filament so they only show up when they're lit, which is called a dead front.
- **It's ready for Wi-Fi sync (the stretch goal).** The firmware already builds each event (start, pause, resume, finish) as JSON in a queue that retries if the connection drops. The part that actually sends it over Wi-Fi isn't finished.

### Design Specifications

The Seeed XIAO ESP32-C6 was chosen because it was provided in class and has built-in Wi-Fi for the sync stretch goal.

The focus length goes from 5 to 60 minutes. It changes in 5-minute steps when the timer is idle and 1-minute steps while it's running, and the default is 25 minutes, the standard Pomodoro length. Short breaks are 5 minutes, and after the last round there's a 15-minute long break. A set can have 1 to 6 rounds, with 4 as the default, which is the standard Pomodoro pattern.

For presence, anything 3 to 150 cm in front of the sensor counts as "someone is here", and it needs 2 readings in a row. The timer waits 60 seconds with nobody there before it pauses (10 seconds in test mode), so it doesn't pause when someone just leans back for a second.

FocusDesk runs on 5 V over USB-C. The LED brightness is capped at 40 out of 255, so the ring draws about 230 mA at most, well within what USB can give. The ring and the HC-SR04 run on 5 V, while the XIAO, encoder and display run on 3.3 V. Because of that, the ring's data line goes through a 74AHCT125 level shifter (3.3 V up to 5 V), and the sensor's 5 V ECHO signal goes through a 1k/2k divider down to 3.3 V so it can't damage the XIAO.

The enclosure is about 120 x 136.5 x 48 mm, in two printed halves plus a knob. It has to be that big to fit the 66 mm LED ring and the sensor below it. All the controls are on top, because pressing the front of a free standing case tipped it over in an earlier design.

The tutorials shaped the design in a few specific ways.

- The **NeoPixel Überguide** is why there is a 1000 µF capacitor across the ring's power, a resistor on the data line, and a 74AHCT125 level shifter. A 5 V ring doesn't reliably read the XIAO's 3.3 V signal.
- The **HC-SR04 datasheet** gave the 60 ms minimum between pings (the code uses 70 ms) and the conversion of 58 µs per cm.
- The **Arduino ESP32 docs** showed that the encoder and the sensor's echo could be read with interrupts instead of `pulseIn()`, which would freeze everything else for up to 30 ms on every ping.
- The **XIAO wiki** showed which pins to avoid. GPIO 3 and 14 run the antenna switch, 9 is BOOT, and 15 is the onboard LED.

The enclosure went through four versions. The first was a square box (October 20).

![Version 1, a square box](assets/images/02-design-v1-square-box.png)

The second was a round disc (October 21).

![Version 2, a round disc](assets/images/03-design-v2-round-disc.png)

The third was the "Halo", built around the PIR sensor (October 23).

![Version 3, the Halo with the PIR](assets/images/04-design-v3-halo.png)

The fourth and final version is taller, to fit the HC-SR04 (December 7).

![Version 4, the final case with the HC-SR04](assets/images/05-design-v4-cad-preview.png)

This is the first sketch, from the start of the project.

![Concept sketch](assets/images/01-concept-sketch.png)

## 2. Hardware & Mechanical Description

### Microcontroller

FocusDesk uses an **ESP32-C6** on a **Seeed Studio XIAO ESP32-C6** board (21 x 17.8 mm), programmed in C++ with the Arduino core for ESP32 3.x. The class provided this board, and the proposal had already picked the ESP32-C6 over the RP2040 because of its built in Wi-Fi for the sync stretch goal.

### Inputs (4)

- **Rotary encoder with push button (KY-040).** Turning it sets the focus length, and pressing it starts, pauses or resumes the timer. It's on pins D2 and D0 for turning and D1 for the push.
- **Ultrasonic distance sensor (HC-SR04).** It measures the distance to whoever is at the desk, so the timer can tell if someone is there. TRIG is on D6, and ECHO is on D7 through a voltage divider.
- **SKIP button (12 mm panel push button, top right).** Pressing it skips the current focus or break, and holding it for 0.8 s resets the timer. It is on D4.
- **BREAKS button (12 mm panel push button, top left).** It sets how many rounds come before the long break, from 1 to 6. It is on D5.

### Outputs (3)

- **LED ring (WS2812B, 24 LEDs).** It shows the time left as a shrinking arc, and its color shows the mode. It is on D10, through the 74AHCT125 and a 330 Ω resistor.
- **7-segment display (TM1637, 4 digits, 0.36 in, with colon).** It shows the exact time left in minutes and seconds, blinks when paused, and shows the rounds setting as "b- 4". CLK is on D9 and DIO is on D3.
- **Buzzer (12 mm passive piezo).** It plays a different short tune at the end of focus, the end of a break, and the end of a set. It is on D8, through a 100 Ω resistor.

### Mechanical & CAD

The enclosure is two 3D-printed halves and a knob, designed in Fusion 360. The print files are in the [cad folder](cad/), and the Fusion 360 files are in [cad/fusion/](https://github.com/29modukr/2029modukuri-ee-capstone/tree/main/cad/fusion).

The case is a round shape, 120 mm wide, 136.5 mm tall and 48 mm deep, with 10 mm rounded edges and a flat base to stand on. It started out as a round disc (v3 "Halo"), but it had to get 30 mm taller after the switch to the HC-SR04, because the sensor's two 16 mm circles didn't fit anywhere on the old face.

In the front shell, the LED ring sits 6.5 mm behind the face and glows through a thin zone, so the plastic itself works as the diffuser. The display sits behind a 0.6 mm skin in the middle of the ring (the dead front), and the HC-SR04's two transducers poke through two 16.4 mm holes below the ring.

On top, a low knob sits on a flat spot at 12 o'clock, with SKIP and BREAKS on either side. That way every press pushes the case down into the desk instead of tipping it over.

The back cover holds the main board and the piezo behind sound holes. The USB-C cable comes in through a 16 x 11 mm opening in the left side and plugs straight into the XIAO.

The CAD model has 2.5 mm screw holes sized for M3 screws, but the finished build does not use screws. The two halves are a snug fit and are held closed with tape. 

The case is designed to print with no supports, using 45 degree chamfers and slopes under every overhang. The front shell prints face down, the back cover outside down, and the knob top down. The print settings are in [Section 5](#tools--machine-settings).

![Front view drawing](assets/images/06-design-v4-front-drawing.png)

### Bill of Materials (BOM)

<iframe src="https://docs.google.com/spreadsheets/d/1fbjNRlUNzbszNFL0lJApl4XtxF2FWlASk7m375USY-0/preview" width="100%" height="500" frameborder="0"></iframe>

[Open the BOM in Google Sheets](https://docs.google.com/spreadsheets/d/1fbjNRlUNzbszNFL0lJApl4XtxF2FWlASk7m375USY-0/edit?usp=sharing)


## 3. Project Management

### Timeline (Gantt Chart)

<iframe src="https://docs.google.com/spreadsheets/d/1fu5KWHMN7Xn52tfttXx1kKnPCDeHtMIe5XGPdFE6a0Q/preview" width="100%" height="500" frameborder="0"></iframe>

[Open the Gantt chart in Google Sheets](https://docs.google.com/spreadsheets/d/1fu5KWHMN7Xn52tfttXx1kKnPCDeHtMIe5XGPdFE6a0Q/edit?usp=sharing)

![Gantt chart](assets/images/gantt-chart.png)

The chart runs from November 9, the class start date, to December 22, when the documentation and the GitHub commit were finished. The case was printed on December 10, the board was soldered and re-soldered between December 10 and 15, and the presentation was on December 16.

The original plan from the proposal started on October 19, with a 50-minute class each day. Week 1 was for ordering parts, breadboarding the encoder, LED ring and buzzer, starting the CAD, and starting the Wi-Fi sync side. Week 2 was for finishing the timer logic and presence pausing and sending the first Wi-Fi event from the device. Week 3 was for soldering the main board, printing the enclosure (two rounds) and the knob, and assembling it. Week 4 was for testing, bug fixes, documentation and the demo.

This is what actually happened, based on the dated project files.

- **Oct 19.** The project started, and the proposal was written.
- **Oct 20.** The first sketch and the v1 square box design were made, the wiring diagram was drawn, and the Tinkercad simulation was started.
- **Oct 21.** The case was redesigned as a round disc (v2).
- **Oct 23.** The v3 "Halo" shape was picked, with the controls on top.
- **Oct 24.** The first full firmware was written, and the controls changed, so START became SKIP, holding SKIP resets, and BREAKS sets the rounds.
- **Oct 31.** The full circuit ran in Tinkercad, and a solderable breadboard was chosen instead of a KiCad PCB.
- **Nov 11.** The design switched to the XIAO ESP32-C6 handed out in class and the BOM was finished.
- **Nov 16.** The real firmware ran in Wokwi on the XIAO.
- **Nov 18.** Heat-set inserts were dropped from the design.
- **Nov 21 to 29.** It was Thanksgiving week and the parts hadn't arrived yet, so the work went into Fusion and the build steps.
- **Mon, Nov 30.** The parts arrived.
- **Dec 1 to 3.** Printable one-page wiring sheets were made for the breadboard and soldering, and the Fusion steps were finished.
- **Dec 7.** The presence sensor switched from the AM312 PIR to the HC-SR04, the sensor code was rewritten, and the case was redesigned taller (v4).
- **Dec 8.** The v4 print files were finished.
- **Thu, Dec 10.** The case was printed and the timer parts were wired the same day, but 3 wires came out.
- **Fri, Dec 11.** Class time went to collecting every supply still needed to finish the board.
- **Sat, Dec 12 to Sun, Dec 13.** The main board soldering was finished, and everything worked on Sunday. On the real board, TRIG and ECHO ended up on opposite pins from the plan, so the code was changed to match.
- **Sun, Dec 13.** During debugging, the knob start lock and a timed demo pause were added, and presence pausing was turned off in a debug version of the code.
- **Mon, Dec 14.** Some wires broke.
- **Tue, Dec 15.** About 2 hours of re-soldering after school got it working again. The Wokwi simulation was also updated to the HC-SR04 version, and the slides were made.
- **Wed, Dec 16.** FocusDesk was presented, working, at the showcase.

### Deadline Reflection

The original four-week plan wasn't met. The project started on October 19, and the finished build was working for the presentation on December 16, so it took about eight and a half weeks instead of four. This is where it slipped and why.

- **The enclosure took much longer than planned.** The plan was to start CAD in week 1 and print in week 3. Instead the case went through four designs. The square box (Oct 20) and the round disc (Oct 21) were replaced within days. The disc tipped over when the front was pressed, which is why all the controls moved to the top in the Halo (Oct 23). Then in December, switching to the HC-SR04 meant redesigning the case again because the sensor didn't fit on the old face.
- **The parts came late.** The physical build couldn't start until the parts arrived on Monday, November 30, after Thanksgiving. Thanksgiving week went into finishing the Fusion model and reading through the build steps, so everything was ready when the parts came.
- **The presence sensor changed late.** When the parts came in, the PIR turned out to be missing from the order, so on December 7 the design switched to an HC-SR04. That meant new wiring (a voltage divider on ECHO), new code and a taller case, all in the last week.
- **The Wi-Fi sync stretch goal isn't finished.** The first Wi-Fi event was planned for week 2. The firmware queues events and prints them as JSON, but the part that actually sends them over Wi-Fi isn't written. The core timer came first because it was the required part.

Some things did go to plan. The timer logic was finished and tested in simulation (Tinkercad, then Wokwi) before anything was soldered, so most of the bugs showed up early. Dropping the KiCad PCB on October 31 also saved time for the enclosure and firmware.

Two things would change next time. First, a lot more pictures would be taken during the build. There are only a few photos of the finished build and none of the breadboard or the soldered board on its own, so it's hard to show every step here. Second, every part would be ordered and checked on day one, so a missing part like the PIR would show up weeks earlier instead of in the last two weeks.

## 4. Engineering & Circuitry

### Wokwi Simulation (current design)

The simulation is online at [FocusDesk on Wokwi](https://wokwi.com/projects/483530932539776001).

The Wokwi simulation matches the design as it stands now. It has the Seeed XIAO ESP32-C6, a 24-LED ring, a TM1637 display, a KY-040 encoder and an HC-SR04 ultrasonic sensor, so the actual firmware runs on the same pins as the real build. On December 15 it was updated to match the final build, replacing the PIR with the HC-SR04 and swapping the encoder's DT and SW pins to match how the real board was soldered.

![Wokwi circuit running focus session](assets/images/wokwi-1-running.png)

![Wokwi circuit running break session](assets/images/wokwi-2-running.png)

The Wokwi runs were simple tests to check that the firmware runs on the XIAO with these parts and pins.

The simulation has a couple of limits. Wokwi doesn't simulate voltages, so the 74AHCT125 level shifter and the 1k/2k divider on ECHO are left out of it. In Wokwi, ECHO goes straight to D7, but on the real board it has to go through the divider, because the real HC-SR04 sends 5 V.

### Tinkercad (original idea)

Tinkercad was the first simulation, of the original idea, before the XIAO or the final parts were available. Tinkercad doesn't have an ESP32, a TM1637 or a rotary encoder, so the circuit is a stand-in on an Arduino Uno running the same timer logic. It used a potentiometer for the knob, a 16x2 LCD for the display, and the NeoPixel ring, a PIR sensor, buttons and a piezo. It ran on October 31. Along the way, two wiring mistakes got fixed, where the ring and PIR grounds weren't connected to the Uno and the button legs were on 5 V instead of GND. The I2C LCD also had to be swapped for a plain LCD because the I2C library broke the sketch in Tinkercad.

The Tinkercad version shows where the project started, and the Wokwi version above is the design as it is now, with the real board, display, encoder and sensor.

![Tinkercad schematic](assets/images/09-tinkercad-schematic.png)

![Tinkercad circuit, an Arduino Uno stand-in with the PIR, ring, LCD, buttons and piezo](assets/images/tinkercad-circuit.png)

### Presence Sensor Change (PIR to HC-SR04 Ultrasonic, December 7)

The original design used an AM312 PIR motion sensor to tell if someone was at the desk. When the parts came in, the PIR turned out to be missing from the order, so on December 7 the design switched to an HC-SR04 ultrasonic distance sensor instead.

This is how the HC-SR04 works. The XIAO sends a 10 µs pulse on TRIG. The sensor sends out a burst of ultrasound and holds ECHO high until the echo comes back, so the length of that ECHO pulse gives the distance, at about 58 µs per centimeter. The code pings every 70 ms and counts anything between 3 and 150 cm as "someone is at the desk". It needs 2 in range readings in a row, so one stray echo doesn't count.

Switching sensors meant changing a lot of other things too.

- **Wiring.** The HC-SR04 runs on 5 V, and its ECHO pin outputs 5 V, which can damage the XIAO (3.3 V max). A 1 kΩ / 2 kΩ voltage divider on ECHO gives 5 V x 2k / (1k + 2k) = 3.33 V at D7. TRIG goes straight to D6, because 3.3 V is enough to trigger it.
- **Code.** New sensor code in `inputs.h` times the ECHO pulse with an interrupt, and `presence_logic.h` does the in range check. The Serial Monitor prints `cm=` and `near=` to show what the sensor sees.
- **Case.** The sensor's two 16 mm transducers didn't fit on the old round face, so the case got 30 mm taller (v4), with two 16.4 mm holes below the LED ring.
- **BOM.** The AM312 PIR came off, and the HC-SR04 and the 1 kΩ and 2 kΩ resistors went on.
- **Simulation.** Wokwi was updated on December 15 to use the HC-SR04.

### Breadboard Prototype

A classmate filmed the breadboard working and has the video. It will be added here when school starts again.

Before soldering, every real part was tested on a solderless breadboard using the same hole positions as the final soldered board, so whatever worked there was exactly what got soldered. Parts went on one at a time, and each one was checked in the Serial Monitor before the next was added. The order was the XIAO alone, then the display, the LED ring (through the 74AHCT125), the knob, SKIP and BREAKS, the sensor and the piezo. The code was in test mode, where 1 focus minute lasts 1 second, so no test needed a 25-minute wait.

The wiring diagram below is correct for everything except the sensor, which is explained after it.

![Wiring diagram](assets/images/07-wiring-diagram-pir-version.png)

These are the problems that came up and how they were fixed.

- **The timer never paused when nobody was at the desk, even though the Serial Monitor said `present=1`.** When nothing is in front of the HC-SR04, the echo never comes back. The sensor code stored that as 0 cm, and 0 is less than 150, so it counted as "someone is here". The fix treats "no echo" as -1 (nobody). The code also prints the real distance (`cm=`) to show what the sensor is seeing, and it requires 2 in range readings in a row so one stray echo doesn't count.
- **The sensor could see the chair or the wall.** 150 cm is far, so the chair back was in range. The fix is to check `cm=` with the desk empty and set `PRESENCE_MAX_CM` below that number.
- **Everything froze for a moment on every sensor reading.** `pulseIn()` waits up to 30 ms for the echo, so the echo is now read with an interrupt instead, and `loop()` never stops.
- **The encoder push and one encoder direction were swapped.** The wires landed on D0 and D1 the other way round, so `ENC_B` and `ENC_SW` were swapped in `config.h` to match the build.
- **Turning the knob sometimes started the timer by accident.** The knob's push switch made a stray click while turning. `KNOB_START_NEEDS_TURN` was added, which ignores a click while idle at the default 25 minutes until the knob is turned to a different length. It's turned off in the final code.
- **3 wires came out right after the timer parts were first wired in the case (Dec 10).** The joints weren't strong enough for the wires being bent into the case, so the rest of the supplies were collected and the soldering was redone over the weekend.
- **Some wires broke the day after everything worked (Dec 14).** They were breaking at the solder joints. About 2 hours of re-soldering on Dec 15 fixed it, and it worked for the presentation.

### Source Code

All the code is in the [code folder on GitHub](https://github.com/29modukr/2029modukuri-ee-capstone/tree/main/code). The firmware is C++ for the Arduino framework, split into files by what they do.

- [`focusdesk.ino`](code/focusdesk/focusdesk.ino) has setup and the main loop, which ties everything together.
- [`config.h`](code/focusdesk/config.h) keeps every pin and setting in one place.
- [`focus_timer.h`](code/focusdesk/focus_timer.h) is the timer state machine (idle, focus, break, paused), with the rounds and the long break.
- [`inputs.h`](code/focusdesk/inputs.h) reads the encoder with interrupts, debounces the buttons (short and long press), and reads the HC-SR04 with an interrupt.
- [`presence_logic.h`](code/focusdesk/presence_logic.h) decides if someone is at the desk from the distance readings.
- [`outputs.h`](code/focusdesk/outputs.h) drives the LED arc, the minutes-and-seconds display and the non-blocking buzzer tunes.
- [`sync.h`](code/focusdesk/sync.h) is the event queue for the Wi-Fi stretch goal. It prints JSON, but the Wi-Fi send isn't written.
- [`test/focus_timer_test.cpp`](code/test/focus_timer_test.cpp) has tests for the timer and presence logic that run on a laptop.

Every pass through `loop()` reads the knob and buttons, pings the sensor if 70 ms have passed, tells the timer what happened, then redraws the ring and display and keeps the buzzer tune playing. Nothing in the loop waits, so the knob and display always respond right away.

The timer logic and presence logic don't have any Arduino code in them, so they can be tested on a laptop. The tests walk through full sessions (start, pause, resume, skip, reset, rounds, long break) and a sit, leave, pause, come back, resume sequence, and they pass.

These are the settings on the final build, in `config.h`.

- `PRESENCE_PAUSES_TIMER = true` makes the timer pause after 60 s with nobody in range and resume when someone is back. It was only off while debugging.
- `FOCUSDESK_TEST_MODE 0` uses real minutes (25-minute default focus, 5-minute break, 15-minute long break) and a 60 s away timeout. `1` (1-second minutes) was used while testing.
- `DEMO_PAUSE_ROUND_2 = false` turns off a timed pause in round 2 that was used while filming.
- `KNOB_START_NEEDS_TURN = false` turns off the knob start lock from the troubleshooting list, so a click at the default 25 minutes starts the timer.

## 5. Build Instructions & Replication

### Step-by-Step Guide

**Part 1. Code and simulation**

1. The software needed is Arduino IDE 2, the **esp32** board package (3.x), and the **Adafruit NeoPixel** and **TM1637** (Avishay Orpaz) libraries.
2. The sketch is [`code/focusdesk/focusdesk.ino`](code/focusdesk/focusdesk.ino). Tools > Board is set to **XIAO_ESP32C6**, and Tools > **USB CDC On Boot** is set to **Enabled**.
3. For the first upload, `FOCUSDESK_TEST_MODE` is set to `1` in `config.h` for 1-second minutes, and the code goes onto the XIAO by itself. The Serial Monitor at 115200 should show the `[boot] FocusDesk ready` line.
4. The [Wokwi simulation](https://wokwi.com/projects/483530932539776001) is an optional way to see how it should behave.

**Part 2A. Test on a solderless breadboard**

1. Each part gets about 15 cm of wire soldered on (3 wires for the ring, 4 for the display, 5 for the encoder, 4 for the sensor and 2 for each button), with a header pin on each free end.
2. The XIAO and the power rails (5 V, 3.3 V, GND) go on the breadboard first.
3. Next come the 74AHCT125 and the LED ring, with the data line through 330 Ω and 1000 µF across 5 V and GND. The ring should light up at this point.
4. The display goes on next, then the knob, then SKIP and BREAKS, then the piezo (through 100 Ω). Each one is checked before the next is added.
5. The HC-SR04 goes on last, with the 1k/2k divider on ECHO. A hand moving in front of it should change the `cm=` number in the Serial Monitor.
6. The full test covers start, pause, skip, reset, rounds and the buzzer, and this is the point to record the breadboard video.

**Part 2B. Solder the main board**

1. The 5 V, 3.3 V and GND rails are marked on the ElectroCookie solderable half breadboard.
2. The two 7-pin female headers for the XIAO are soldered first, then the wires that run under it.
3. Next come the power jumpers, the DIP-14 socket and the level shifter's wiring, with the unused enable pins 4, 10 and 13 tied to GND.
4. Then the resistors (330 Ω, 100 Ω, 1k and 2k) and the 1000 µF capacitor go on.
5. Each part's wires are soldered to the board. The buttons come last, because their wires have to go through the button holes in the case first.

The board layout below shows every hole. The sensor is the only change, and it's covered in Section 4.

![Board layout](assets/images/08-board-layout-pir-version.png)

**Part 3. Print and assemble**

1. The real parts are measured with calipers and compared to the model. The HC-SR04 cans should be 16.0 mm across and 26 mm apart, the ring 66 mm, the display 42 x 24 mm, the buttons 12 mm, and the encoder should have an M7 bushing.
2. The knob prints first, to check the fit on the encoder shaft, then the back cover and front shell, from the [print files](cad/).
3. The prints are cleaned up, and every hole is test-fit.
4. Black tape lines the inside of the face everywhere except the ring channel, display window and sensor holes, so only those glow.
5. The HC-SR04 cans push into their sleeves from the inside until they're level with the face, and hot glue keeps them in place.
6. The ring, display, knob and buttons fit into the front shell, and then the button wires are soldered to the board.
7. The board mounts in the back cover. Everything is tested with the case open, then the two halves are pressed together and taped closed.
8. Finally, `FOCUSDESK_TEST_MODE` goes back to `0` in `config.h` for real minutes, and the code is uploaded again.

![Print plate](assets/images/10-bambu-plate-preview.png)

### Tools & Machine Settings

The soldering was done with a temperature-controlled soldering iron set to 330 °C, rosin-core solder and solder wick. Other tools were flush cutters, wire strippers for 26 AWG wire, tweezers and helping hands. A multimeter in continuity mode checked for shorts before the first power-up and checked the divider resistances, and digital calipers measured the parts before the CAD was finalized. A hot glue gun held the sensor in place, and a heat gun or lighter shrank the heat shrink.

The case was printed on a **Bambu Lab A1** on Thursday, December 10, in white PLA (from the BOM). The front shell printed face down, the back cover outside down, and the knob top down. Additional settings were 0.20mm layer height, 15% infill, a 220°C nozzle temperature, and a 55°C build plate temperature.

### Digital Files Archive

Everything is in this repository.

- The Arduino firmware (7 files) and the laptop tests are in [code/](code/).
- The Wokwi circuit (`diagram.json`) is in [code/wokwi/](https://github.com/29modukr/2029modukuri-ee-capstone/tree/main/code/wokwi), and the Tinkercad sketch is in [code/tinkercad/](https://github.com/29modukr/2029modukuri-ee-capstone/tree/main/code/tinkercad).
- The online Wokwi simulation is at [wokwi.com/projects/483530932539776001](https://wokwi.com/projects/483530932539776001).
- The front view drawing and the model scripts are in [cad/](cad/).
- The Fusion 360 files (front shell, back cover, knob, and all the parts together) are in [cad/fusion/](https://github.com/29modukr/2029modukuri-ee-capstone/tree/main/cad/fusion).
- The STL print files are in [cad/print-stl/](https://github.com/29modukr/2029modukuri-ee-capstone/tree/main/cad/print-stl).
- The Bambu Studio print files are in [cad/bambu/](https://github.com/29modukr/2029modukuri-ee-capstone/tree/main/cad/bambu).
- The wiring diagram and board layout are in [assets/images/](assets/images/).

## 6. Final Prototype Showcase

### Functionality

<video src="assets/media/final-demo.mp4" controls width="640"></video>

[Final demo video (54 s)](assets/media/final-demo.mp4)

The video shows the finished FocusDesk in its case, with captions on screen. It starts with a focus round in progress, with the red-orange ring counting down around the display, and a press of the knob. Then the left button (BREAKS) changes the number of focus sessions, and the right button (SKIP) moves on to the next phase. After that comes a short break with a noise from the buzzer, and the next focus round starting by itself. Once all the focus sessions are done, the long break runs, and then the timer goes back to the default 25:00 and waits until the knob is pressed. At the end, the person leaves, and the timer gives the time back and pauses.

Together, this shows the knob, both buttons, the HC-SR04, the LED ring and the display all working together in the finished case.

### Finish & Packaging

This is FocusDesk from the front while it's running, with the LED ring lit, 25:00 on the display, the HC-SR04 below the ring, and the knob and buttons on top.

![FocusDesk running](assets/images/build-front-lit.png)

This is the inside with the back cover open, showing the board, the wiring, the encoder under the knob and the black tape on the face.

![Inside the case](assets/images/build-inside.png)

This one shows the main board and the knob's encoder being fitted into the front shell.

![Fitting the board into the front shell](assets/images/build-inside-2.png)

The case closes without screws, because the two halves are a snug fit and are held together with tape. Every part is soldered straight to the main board with no connectors. The trade-off is that the back cover stays attached by its wires when the case is open, so it lies open beside the front shell. Black tape inside the face blocks the light everywhere except the ring, the display and the sensor holes.

The inside photos show that the wiring is crowded. Every wire is soldered straight to the board, so there are a lot of loose lengths inside the case. Next time the wires will be cut to length and bundled, and more photos of the inside and the soldered board will be taken during the build.

### Media Integration

All the photos are in [`assets/images/`](assets/images/) and the videos are in [`assets/media/`](assets/media/).

## Use of AI

The idea for FocusDesk was entirely original. The closest similar project, the Adafruit NeoPixel Pomodoro Timer, was found only after the design was done.

AI (Claude) was used as a tool during the project. It helped write and debug the microcontroller code, helped with the Fusion 360 files, create wiring diagrams, and find components.

The physical build was done by hand, including the breadboard wiring, soldering, assembly, and final testing. When wires broke loose before the presentation, the repairs were done by hand too.