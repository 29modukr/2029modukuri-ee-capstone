# FocusDesk

## 1. Project Overview & Research
* **Project Choice:** FocusDesk is desktop pomodoro timer that pauses itself when the user leaves the desk. A knob sets the session length and starts the timer. A ring of 24 LEDs counts down as a shrinking arc around a 4 digit display that shows the exact time left. A motion sensor on the front checks wheter someone is still at the desk. If it detects nothing for 60 seconds, the timer pauses, and it resumes when the user sits back down. A piezo buzzer plays a short tune at the end of each focus block and each break.

The project addresses a common problem with Pomodoro timer, which is walking away mid session and returnign to a timer that kept running. Phone timers exist but bring attention to the phone, which defeats the purpose. FocusDesk is a physical timer that needs no supervision. As a strech goal, the device sends each session event (start, pause, resume, finsih) over Wi-Fi to a seperate focus tracking web platform.

A successful project:
- Runs full focus and break cycles on its own, with repeating rounds and a long break after the last round
- Pauses automatically when the user leaves and resumes when they return, without false pauses while they sit still
- Shows the time both at a glance using the LED ring and exactly using the display
- Framed in a finished, 3D printed case that stands on its own and does not tip when the controls are pressed
- Logs ever sesion to a platform over Wi-Fi, and keeps working as a normal timer when Wi-Fi is down

**Inspiration & Attribution:** FocusDesk did not start from a existing project. The idea came from a growing problem. Apps, feeds, and notifications are built to steal attention, and each interruption makes it harder to get back into focused work, so less and less gets done in a sitting. The Pomodoro Technique, created by Francesco Cirillo, is the answer (work in short timed blocks with breaks in between), but phone and broswer timers cause users to use the very devices that distract them.

Similar builds already exist. During research, the clostest one was A Neopixel Pomodoro Timer by [Dave Astels](https://learn.adafruit.com/a-neopixel-pomodoro-timer?view=all). It was looked for comparsion only. No code, wiring, or CAD from it is used.

* **Originality:** Compared with the Adafruit timer and with phone timer apps, FocusDesk differs in these ways:

- Presence aware. The PIR sensor pauses the timer when the user leaves and resumes it when they return. Time away does not count as focus time. Touching the knob also counts as presence.
- Two displays in one. The LED ring is for a quick glance, and the 7 segment display inside it gives the exact time. The ring color shows focus mode (focus, break, paused).
- Wi-Fi sync to a platform. Each event is sent as an HTTPS POST to a endpoint written for this project. Events are queued and retried if the connection drops, so the device never depends on the network.
- A rounded "Halo" case with controls that sit on the top, so presses push the case into the desk instead of tipping it over.

* **Design Specifications:** 
Microcontroller: ESP32-C6, chosen for its built in Wi-Fi for the sync. It supports 2.4GHz only, so the demo uses a phone hotspot since the school network has a login page that devices can not get past
Timer: focus length 5 to 60 minutes in 5 minute steps when idle, adjustable by 1 minute while running. Defaults: 25 minute focus, 5 minute short break, 15 minute long break.
Presence: Pauses after 60 seconds with no motion. The 60 second window filters out moments of sitting still. If the PIR still causes false pauses, an LD2410 mmWave sensor can replace it, since it detects a person who is only breathing.
Power: USB-C, 5V. LED brightness is capped in firmare, so the ring draws about 230 mA at worst, so within USB limits.
Voltages: the ring runs on 5V, so its data lien passes through a 74AHCT125 level shifter from the ESP32's 3.3V. The cnoder PIR, and display run on 3.3V.
Wiring: every part is soldered directly to the main board with no connectors, and the USB-C cable plugs straight into the XIAO through an opening in the side of the case. This means fewer parts adn nothing to work loose. The only tradeoff is that the case does nto fully come apart
Enclosure: about 120 x 107 x 48 mm, two printed pieces joined with 4 M3 screws into heat set inserts.

Tutorials and references:

- [Adafruit Neopixel Uberguide](https://learn.adafruit.com/adafruit-neopixel-uberguide): powering the ring, the capacitor across the supply, the resistor on the data line and the level shifter.
- [Adafruit PIR sensor guide](https://learn.adafruit.com/pir-passive-infrared-proximity-motion-sensor): how PIR sensors trigger and why they miss a person sitting still.
- [Arduino core for ESP32 docs](https://docs.espressif.com/projects/arduino-esp32/en/latest/): board setup, pins, and Wi-Fi.
- [TM1637 Arduino library](https://github.com/avishorp/TM1637)by Avishay Orpaz: the 7-segment display.

## 2. Hardware & Mechanical Description
**Microcontroller:** ESP32-C6 on a Seeed Studio XIAO ESP32-C6 board, programmed in C++.

* **Inputs:** [List at least 2 input components (e.g., sensors, switches, buttons) and their purpose/function in the project]

* **Outputs:** [List at least 2 output components (e.g., LEDs, motors, displays, buzzers) and their purpose/function in the project]
* **Mechanical Parts:** [Describe your enclosure or mounting design, CAD details, and 3D printing requirements]
* **Bill of Materials:** [Embed a Google Sheets Bill of Materials with hyperlink to the available datasheets-I will provide the template soon]

## 3. Project Management
* **Timeline:** [Embed your Gantt chart project schedule-I will provide the template]
* **Deadline Reflection:** [Discuss whether you met your deadlines] [If you did not meet your deadlines, explain why not, noting that most projects do not go according to plan]


## 4. Engineering & Circuitry
* **Simulations:** [Include documentation and screenshots of your simulation in Wokwi ]
* **Prototype:** [Include documentation and video of your breadbaord circuit working]
* **Source Code:** [Provide a link to your documented microcontroller code]


## 5. Build Instructions & Replication
* **Step-by-Step Guide:** [Provide step-by-step instructions that are clear and easy to replicate] [You may use existing instructions if you include credit and discuss any changes that you made]
* **Tools Used:** [List what tools you used, including hand tools and Fab Lab equipment] [Include any specific machine settings used]
* **Digital Files:** [Link all files you included, such as Arduino, MicroPython, Adobe, Corel Draw, and Fusion 360 files]


## 6. Final Prototype Showcase
* **Functionality:** [Demonstrate that your input(s) and output(s) are working]
* **Finish:** [Showcase your case and wiring (packaging)]
* **Media Integration:** [Embed detailed photos and/or videos of the final build] [Ensure that all media can be accessed by the viewer]