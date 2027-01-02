# Flatpack2 CYD Controller

Touchscreen controller for an **Eltek Flatpack2 48/2000 HE** rectifier, running on an
**ESP32-2432S028R "Cheap Yellow Display"** (2.8" 320x240, resistive touch) with an external
3.3 V CAN transceiver.

What it does:

* Logs into the rectifier over CAN and keeps the login alive. It finds the serial number by itself.
* Sets the **output voltage**, the **current limit** and the **over-voltage protection (OVP)**, live.
  The current limit only acts while the output can stay above about 43.5 V. It is not short-circuit protection
  (see Known uncertainties).
* Shows output **V / A / W**, **mains input voltage**, **intake and outlet temperatures**, energy (Wh/kWh, Ah),
  the rectifier state (Normal / Walk-in / Warning / Alarm / Offline) and decoded warning and alarm flags.
* Stores the rectifier's own **default voltage**. The rectifier uses it whenever no controller is logged in.
* Remembers the last applied settings in flash. The on-board RGB LED shows the state.

> ⚠️ **Read the Safety section and the Disclaimer before wiring anything.** This involves mains voltage and a 2 kW, 40 A DC source.

**Download:** use the green **Code → Download ZIP** button, unzip, and open `Flatpack2_CYD/Flatpack2_CYD.ino` in the
Arduino IDE. See [arduino/README_ARDUINO.md](arduino/README_ARDUINO.md) for the setup.

**Versions:**

| Version | Where | For |
|---|---|---|
| **1.4**, standalone | `main` branch | The CYD on its own: control, display, and the fast current limit. No extra hardware beyond the CAN board. |
| **1.5**, with output switch | `output-switch` branch | Everything in 1.4, plus an **OUTPUT ON/OFF** button driving an external solid-state DC switch (e.g. W6PQL) in the DC output. |
| **1.6**, trial | `fast-ovp` branch | Everything in 1.5, but the switch is one or two bare P-channel MOSFETs, and the CYD measures the voltage itself on IO35 and switches the output off within about 2 ms if it goes too high. The trip point follows the voltage you set. **Not yet tested on hardware.** |

Pick the branch on GitHub (the branch menu above the file list), then **Code → Download ZIP**.

**Firmware 1.6 trial (2026-12-31).** The version is printed on the serial monitor at boot (115200 baud).

| Version | Date | Changes |
|---|---|---|
| 1.6 (trial) | 2026-12-31 | **Fast over-voltage trip.** A divider from the rectifier's DC+ to IO35 lets a high-priority task check the voltage about every 0.2 ms and switch the output OFF within about 2 ms. The trip point is the set voltage + 3 V (max 59 V) and follows it. **CAL ADC** button on the ALARMS page. Cross-check against the rectifier's reading blocks the output if the divider fails. Output switch is now one or two bare PMOS (circuit in `docs/`). Untested on hardware. |
| 1.5 | 2026-12-30 | **Output ON/OFF** button on the STATUS page, driving an external solid-state DC switch (e.g. W6PQL) from IO17. Starts OFF; two taps to switch ON, one to switch OFF. Energy total moves to the ALARMS page when the button is fitted. |
| 1.4 | 2026-12-30 | Current calibration `IOUT_OFFSET` (default +0.20 A), added only when the rectifier reports current, and used by the display, watts, energy and the fast current limit. |
| 1.3 | 2026-12-30 | **Fast current limit** option (SETTINGS page, off by default): the CYD lowers the voltage itself when the current is over the limit, instead of waiting 10–15 s for the rectifier. Display-only voltage offset (`VOUT_DISPLAY_OFFSET`, default +0.30 V) so the screen matches a meter. |
| 1.2 | 2026-12-23 | The **LIMIT** tag on the amps tile now lights only when the rectifier reports its own *Current limit* flag. Before, it compared the reading with the setpoint and lit falsely at low limits. |
| 1.1 | 2026-12-23 | Header shows **CC LIMIT** when the rectifier is current limiting. README: the current limit does not act below about 43.5 V (1 A into 3 Ω gave about 14 A). |
| 1.0 | 2026-12-23 | First public release. Runs on a real Flatpack2 48/2000 HE. DISPLAY page (V/A/W colours, brightness, touch calibration). Fixed false OFFLINE flashes. |

![Screens](docs/screens.png)

*Screens rendered on a PC from the firmware's layout; on the CYD the big numbers use a 7-segment font.*

---

## 1. Hardware

| Item | Notes |
|---|---|
| ESP32-2432S028R (CYD) | Single-USB (ILI9341) or dual-USB revision |
| 3.3 V CAN transceiver board | SN65HVD230 (or TJA1051T/3, MCP2562 with VIO = 3.3 V). Do **not** use a 5 V-only MCP2551/TJA1050 directly on the ESP32 pins. |
| 48 V to 5 V buck converter | Input rated ≥ 60 V (e.g. XL7015 or LM2596HV based), 5 V at 1 A out. Used to power the CYD from the rectifier's output. |
| 120 Ω resistor | CAN termination at the rectifier end, if the bus needs it (see below) |
| JST 1.25 mm 4-pin lead | Usually supplied with the CYD |

### CYD pin choice

On the CYD, the display, touch, SD card, RGB LED, LDR and speaker use most GPIOs. The free ones are on the
**CN1** connector (`GND, IO22, IO27, 3V3`) and the **P3** connector (`GND, IO35, IO22, IO21`).
IO21 drives the backlight, so it is not free. CN1 gives power and both CAN signals on one cable:

| CYD CN1 | SN65HVD230 board |
|---|---|
| 3V3 | VCC / 3V3 |
| GND | GND |
| IO27 | **CTX** / TXD (ESP32 output) |
| IO22 | **CRX** / RXD (ESP32 input) |

The pins can be changed in `Flatpack2_CYD/config.h` (`CAN_TX_PIN`, `CAN_RX_PIN`). IO35 on P3 is input-only, so it
works as an RX pin. If you don't use the SD card, its pins (IO5, IO18, IO19, IO23 on the TF socket) also work.

### Bus wiring

```
 CYD CN1 ──► SN65HVD230 ── CANH ───────────── CANH ┐
                      └─── CANL ───────────── CANL ├─ Flatpack2 signal connector
                      GND ─────────────────── DC-  ┘   (rectifier NEGATIVE output)

 Flatpack2 DC+ / DC- ──► 48V→5V buck ──► CYD P1 "VIN" (5 V) and GND
```

* **The CAN bus is referenced to the rectifier's negative output (DC-).** The transceiver GND **must** connect to DC-.
  Without it, transceivers get destroyed (the6p4c lost three that way).
* Bitrate is **125 kbit/s** with extended 29-bit IDs. The firmware handles this.
* A CAN bus wants 120 Ω at each end. Most SN65HVD230 boards already have one fitted. On a short
  bench lead, that one is often enough. If you see TX errors or BUS-OFF on the ALARMS page, add 120 Ω across
  CANH/CANL at the rectifier.
* Powering the CYD from the rectifier through the buck keeps everything on one ground. If you plug the
  CYD into a PC by USB at the same time, the PC ground becomes tied to DC-. That is fine with an isolated or
  floating 48 V system. Be careful if DC- is tied elsewhere (vehicle chassis, battery bank with an earthed negative).
* **Pinout of the Flatpack2's rear connector:** check it for your exact unit (HE vs non-HE, and adapter
  board or power shelf vs bare connector) against a trusted community pinout before you connect anything. Some
  units also need an enable link on the signal pins before the output turns on. Those pinouts are not reproduced
  here on purpose. A wrong pin here can put mains voltage on your CAN wiring.

### Optional output ON/OFF switch

The Flatpack2 has no known CAN "output off" command, and turning the voltage down only gets to about 43.5 V. So the
output button drives an **external solid-state DC switch** in the DC output, such as the
[W6PQL high-current DC switch](https://www.w6pql.com/high_current_solid-state_dc_switch.htm) (48 V version, or the
100 V-device version for more margin). Its **ON** port is grounded to turn it on (about 5 mA).

```
 Flatpack2 DC+ ──┬──────────► DC switch IN ── DC switch OUT ──► load +
                 └─► 48V→5V buck ─► CYD 5 V       (buck BEFORE the switch, so the CYD stays powered)
 Flatpack2 DC- ─────────────────────────────────────────────────► load -
```

**Choosing the switch.** For 44–50 V use, the standard W6PQL kit on its **48 V setting** (about 35–58 V) is fine,
within its current rating (the base board is quoted at 30 A; use the bigger version above that). Allow for the
Flatpack2's **stored default voltage** too (often 53.5 V), which it returns to if the CYD stops talking. Lower the
**OVP** on the SETTINGS page to about **57 V** to keep the switch inside its range.

**Driving the ON port.** The port may sit near the supply voltage when open, so whatever pulls it to ground must be
rated for well above 57 V. Use one of these two options:

**A. High-voltage optocoupler (isolated, simplest).** Use a **TLP785 GB-rank** (80 V, CTR 100–600 %) or an
**SFH617A-3** (70 V, CTR 100–200 %). A plain PC817 is *not* suitable: it's rated for 35 V, and an unranked one only
guarantees 50 % CTR.

| From | To |
|---|---|
| CYD 3V3 | 220 Ω → opto pin 1 (LED anode) |
| Opto pin 2 (LED cathode) | **IO17**, the blue LED's resistor pad on the back of the CYD |
| Opto pin 4 (collector) | DC switch **ON** port |
| Opto pin 3 (emitter) | DC switch ground (the terminal its ON port is grounded to) |

Set `OUTPUT_SWITCH_ACTIVE_LOW 1` (the default). 220 Ω gives about 9 mA through the LED, so it sinks well over the
switch's 5 mA. The blue on-board LED lights while the output is on.

**B. Any opto you have (e.g. a PC817) plus a 2N5551.** Wire the LED side as in A (3V3 → 220 Ω → pin 1, pin 2 → IO17).
Connect opto pin 4 to CYD 3V3, and opto pin 3 → 1 kΩ → 2N5551 base, with 10 kΩ from base to emitter. The 2N5551
emitter goes to GND/DC- and its collector to the **ON** port. The opto then only ever sees 3.3 V. This needs the
switch's ground to be the same as DC-, so the opto gives **no isolation** here. It does keep the output off
while the ESP32 resets, though. Keep `OUTPUT_SWITCH_ACTIVE_LOW 1`.

**For both:** measure the ON port's open-circuit voltage to the switch's ground before connecting. While the
ESP32 is resetting, the output stays off.

**Don't drive a transistor straight from IO17.** The CYD's blue LED runs from 3.3 V to IO17. While the ESP32
resets and boots, the pin floats, and the LED pulls it partway up. That can be enough to turn a directly driven
transistor, and so the output, partly or fully on. With an opto LED on the pin, as in A and B, nothing conducts
while the pin floats.

* No switch fitted? Set `OUTPUT_SWITCH_PIN -1` in config.h, and the button disappears.
* The output always starts **OFF** at power-up or after a reset. Switching **ON** needs two taps within 3 s.
  **OFF** is a single tap.
* The switch's **DISABLE** port isn't used. You can wire it to your own emergency stop.
* This is a convenience switch, **not safe isolation** for working on the wiring. A failed MOSFET usually fails *on*.
* Not yet tested on hardware.

### v1.6 trial: bare PMOS switch with fast over-voltage trip

![PMOS output switch with fast over-voltage trip](docs/v1.6-pmos-ovp-schematic.png)

The rectifier only reports its voltage over CAN a few times a second, and its own OVP is set well above the working
voltage. v1.6 adds a **fast trip** of its own: a divider (R6/R7) feeds the rectifier's voltage to **IO35**, a free
input-only ADC pin on the CYD's **P3** connector. While the output is ON, a high-priority task reads it about every
0.2 ms and switches the output OFF when 3 readings in a row are over the trip point, typically **within about 2 ms**.
The MOSFETs then turn off in well under a millisecond through R2.

**Circuit (see drawing).**
* **T1** is a 100 V P-channel MOSFET in the positive lead (IXTP76P10T: 76 A, 25 mΩ at 10 V, gate ±15 V).
  For more than about 10 A, add **T2** in parallel (source to source, drain to drain), each with its own 22 Ω gate
  resistor (R4, R5). With T1 alone, R4 can be a wire link.
* **Gate drive.** When the opto is off, R2 (2k2) holds the gate at the source: the output is **off**. This is also
  what happens while the ESP32 resets or has no power. When the opto turns on, R3 (6k8, 1 W) pulls the gate down and
  D1 (12 V zener) clamps it to a safe 12 V (about 10.7 V at 44 V supply, enough for full turn-on).
  R3 dissipates about 0.3 W at 57 V, so use a 1 W part.
* **IC1** must be a **TLP785 GB** or **SFH617A-3**: its transistor sees the full supply voltage when off. Not a PC817.
  The LED side is the same as v1.5: 3V3 → 220 Ω → pin 1, pin 2 → **IO17**.
* **R6/R7 = 100k/3k9, 1 %.** 57 V gives 2.14 V at IO35 (full scale about 80 V). A 4k7 would put 57 V at 2.56 V,
  where the ESP32's ADC gets non-linear, so 3k9 is used. C1 (10 nF) filters switching noise (time constant about
  37 µs). The divider is on the **rectifier side** of the switch, so it reads with the output off and can be calibrated
  and checked at any time.
* **The CYD's GND is DC-** here (it already is, through the CAN board and the buck), so this circuit is not isolated.
* Heatsink the MOSFETs and insulate their tabs: the tab is the drain, which is the output.
* Inductive load (motor, relay, long cable)? Fit a freewheel diode (D2, e.g. MBR20100) across the output. Large
  capacitors on the load side need a pre-charge resistor, or the switch-on surge can damage the MOSFETs.

**PCB.** Single-sided through-hole boards for this circuit are in [hardware/pmos-ovp-pcb](hardware/pmos-ovp-pcb/README.md),
in two versions: **LID** fits inside the Flatpack2 rear cover under the printed lid, and **UPRIGHT** is a board of its
own with upright MOSFETs. Each has Gerbers, a 1:1 print for toner transfer, and the parts placement. Not yet built.

**Trip point tracks your set voltage.** It is **Vset + 3 V** (`OV_TRIP_MARGIN`), capped at **59 V** (`OV_TRIP_MAX`).
When you raise the voltage, the trip point goes up *before* the new voltage is sent. When you lower it, the trip point
only comes down once the measured voltage has been below the new point for 300 ms, so turning the voltage down never
trips the output.

**Calibration.** The ADC works from the nominal resistor values out of the box (within a few %). For accuracy, with the
rectifier online and above 40 V, press **CAL ADC** on the ALARMS page. It scales the ADC to match the rectifier's own
reading (plus the display offset) and stores it in flash. It refuses if the reading is more than 15 % off, which means
a wiring fault. The ALARMS page shows the trip point, the ADC voltage, and whether it is calibrated.

**Self-check.** If the ADC and the rectifier disagree by more than 3 V for 2 s (divider open, wrong value, pin not
connected), the output is switched off and can't be switched on until they agree. The button shows **OVP SENSE?**.

**When it trips** the button shows **OVP TRIP** in red and the serial monitor logs the voltage. Tap once to clear it,
then the usual two taps to switch on again. It won't switch on while the voltage is still above the trip point.

**Things to know:**
* If the CYD loses CAN, the rectifier goes back to its **stored default voltage** (often 53.5 V) after about 15 s.
  If that is above your trip point, the output trips, which is the safe outcome. Use **SAVE AS PSU DEFAULT** to set a
  default that suits your load.
* `OV_TRIP_ENABLE 0` in config.h builds it without the trip (same as v1.5).
* The trip is in software. A crash resets the ESP32, and a reset turns the output off. A lock-up that isn't caught
  would leave the output on and unprotected, so keep the rectifier's own **OVP** set sensibly as a backstop.
* **Not yet tested on hardware.** Check the trip with a variable supply on the divider before trusting it.

---

## 2. Building and flashing

The code lives in the **`Flatpack2_CYD/`** sketch folder. The Arduino IDE and PlatformIO both build from it.
All user settings are in `Flatpack2_CYD/config.h`.

### Arduino IDE

See **[arduino/README_ARDUINO.md](arduino/README_ARDUINO.md)**. In short: install the esp32 core plus the **LovyanGFX**
library (the only one needed, since it drives the touch screen too), open `Flatpack2_CYD/Flatpack2_CYD.ino`, pick **ESP32 Dev Module** and upload.
No library files need editing, because the display and touch are configured in `cyd_display.h`.

### PlatformIO

1. Install [PlatformIO](https://platformio.org/) (VS Code extension or CLI).
2. Pick the environment:
   * `cyd_ili9341` for the common single-micro-USB CYD
   * `cyd_2usb` for the USB-C + micro-USB revision (ST7789 panel, colour inversion on)
3. Run `pio run -e cyd_ili9341 -t upload`, then `pio device monitor` (115200 baud).

The serial monitor prints a status line every 2 s.

**Touch calibration.** On the very first boot, the screen asks you to tap four arrow tips. Use a stylus if you
have one. The result is saved in flash. To redo it, press **TOUCH CAL** on the DISPLAY page. If touch is so far
off that you can't reach that button, hold a finger on the screen while powering up. Until the first
calibration is done, the controller doesn't log into the rectifier, so the rectifier stays at its own default.

---

## 3. Using it

**STATUS page**: large output volts, amps and watts. Mains input, intake and outlet temperature, and energy are on the
right. With an output switch fitted, the **OUTPUT ON/OFF** button replaces the energy line (energy moves to ALARMS). A yellow **LIMIT** tag appears when the rectifier itself reports that it is current limiting.
The applied setpoints are shown under the watts.

**SETTINGS page**:
* `-` / `+` change the voltage (0.1 V steps), the current limit (0.5 A steps) and OVP (0.1 V). Hold a button to repeat. After 2.5 s
  it steps 5x faster. Edited values turn **amber** until you press **APPLY**.
* **APPLY** sends the values straight away, re-sends them every 5 s, and saves them to flash.
* **FAST CURRENT LIMIT ON/OFF** (off by default, saved in flash). The rectifier's own current limit takes 10–15 s
  to pull the voltage down, but it follows a *voltage* change almost instantly. With this on, the CYD lowers the
  voltage setpoint itself whenever the measured current is over the limit, then raises it again (about 2.5 V/s, or
  5 V/s with no load) when the current drops. The rectifier's own limit stays set to the same value as a backstop.
  While it is acting, the amps tile shows **LIMIT** and the STATUS page shows *Fast limit: xx.x V*. Things to know:
  * It works on the corrected current reading (see `IOUT_OFFSET`), so its accuracy depends on that calibration.
  * Near the limit, the voltage may wobble slightly as the two loops interact. Tune `CC_ASSIST_*` in config.h if it hunts.
  * When the load is removed, it takes a few seconds to climb back to your set voltage.
  * It is **not** fast protection. If the CYD resets or loses CAN, the rectifier goes back to its default voltage
    and full current limit.
  * It is **not yet tested on hardware.**
* **SAVE AS PSU DEFAULT** needs two taps. It writes the current *voltage* into the rectifier's own memory. The
  rectifier uses this voltage stand-alone and **when it loses the controller**. Set it to a value that is safe for your load.

**ALARMS page**: decoded warning and alarm bits, plus CAN link stats (PSU ID, RX/TX frame counts,
TX errors, Ah, **Drops** = times the status stream stopped for over 3 s), the boot count with the last reset reason
(e.g. BROWNOUT, WATCHDOG), and a kWh reset button. In v1.6 the lower left shows the over-voltage **trip point**, the
**ADC voltage** and whether it is calibrated, with the **CAL ADC** button.

**DISPLAY page**: `<` / `>` pick the colour of the big VOLTS, AMPS and WATTS readings (12 choices).
`-` / `+` set the backlight brightness. **TOUCH CAL** reruns the touch calibration. All of it is saved in flash straight away.

Limits enforced by the firmware (`Flatpack2_CYD/config.h`): 43.5–57.6 V, 1.0–41.7 A, OVP ≤ 59.5 V and always ≥ Vset + 0.5 V.

---

## 4. Protocol summary (what the firmware sends and decodes)

| Dir | CAN ID | Payload | Use |
|---|---|---|---|
| RX | `0x05XX4400` | serial[6], 0, 0 | Rectifier asks for a login (about every 15 s). Serial auto-detected here. |
| RX | `0x0500xxxx` | `1B`, serial[6], 0 | Bus introduction, about every 2 s (also used for serial detection) |
| TX | `0x05004804` | serial[6], 0, 0 | Login as ID 1 (`0x050048XX`, XX = ID×4). Must repeat within about 15 s. |
| TX | `0x05FF4004` | Imax dA LE, Vset cV LE, Vset cV LE, OVP cV LE | Setpoints, short walk-in (`…4005` = long walk-in) |
| RX | `0x05XX40YY` | Tin, I dA LE, Vout cV LE, Vin V LE, Tout | Status. YY: 04 normal, 08 warning, 0C alarm, 10 walk-in |
| TX | `0x05XXBFFC` | `08`, `04`/`08`, `00` | Request warnings / alarms |
| RX | `0x05XXBFFC` | `0E`, sel, 0, bits1, bits2, 0, 0 | Warning / alarm bit fields |
| TX | `0x05XX9C00` | `29 15 00`, V cV LE | Store default (stand-alone) voltage. Takes effect at logout. |

LE = little endian, dA = 0.1 A, cV = 0.01 V.

### Known uncertainties (community reverse engineering, not an official Eltek spec)

* **The current limit only works above the minimum output voltage (about 43.5 V).** The rectifier
  will not drop its output below its minimum voltage in constant-current mode
  ([neggles/flatpack2s2 protocol notes](https://github.com/neggles/flatpack2s2/blob/main/docs/Protocol.md)).
  A load that draws more than the limit even at 43.5 V just gets 43.5 V and whatever current that gives.
  **Bench test result:** with the limit set to 1 A and a 3 Ω resistor, the output went to about 14 A
  (43.5 V / 3 Ω ≈ 14.5 A). That is this floor at work, not the limit failing, but **it does mean the limit
  cannot protect a low-resistance load or a short**. It is meant for loads that hold their own voltage in the
  rectifier's range, such as charging a 48 V battery. To see the limit work on a resistor, pick a limit between
  43.5 V / R and Vset / R, and **make sure the load is rated for Vset² / R watts** (what it takes before the limit
  acts). Example: an 18 Ω load rated for at least 200 W at 57 V, with a 2.5 A limit. That load would draw
  3.2 A (180 W) unlimited, but it should settle at about 45 V and 2.5 A (about 110 W).
* Current-limit scaling is deciamps (0.1 A) in bytes 0–1 of `0x05FF4004`, as in the community sketches and
  neggles' notes. Limiting does act (see What was tested), though the reported current may read 0.2 to 0.3 A low.
  A 1 A setting settled at about 2.3 A shown, so the
  rectifier may have a **minimum effective current limit** around 2 to 2.5 A. The voltage also ramps down
  **slowly**, over about 15 s, which looks like the rectifier's own regulation loop or walk-in rate rather than
  anything the firmware can change. So the limit is not a fast protection.
* Bytes 2–3 ("measured voltage", used for remote-sense calibration) and bytes 4–5 ("desired voltage") of the
  setpoint frame are both sent as Vset, as neggles' notes advise when there is no external voltage feedback.
* Status state `0x08` is listed as "warning" by the6p4c and as "constant current" by neggles. With the
  limit active, the rectifier raises the *Current limit* warning bit. When that is the only flag set, the header shows **CC LIMIT**
  instead of WARNING.
* `…4004` vs `…4005` (5 s vs 60 s walk-in) comes from forum code comments.
* The serial number is assumed to be BCD (shows the same as the label). If auto-detect fails, enter it in
  `PSU_FIXED_SERIAL`.
* There is **no "output off" command** in the known protocol. The lowest you can go is 43.5 V and 1 A.
* Mains voltage is reported in whole volts. Temperatures are in whole °C.
* Alarm bit names come from the6p4c's table. Some names (e.g. "internal voltage" vs "inner voltage") are guesses.

### Fail-safe behaviour you should know

If the controller stops logging in (power loss, crash, unplugged CAN), the rectifier logs out after about
15 s. It then goes back to its **stored default voltage and its full current limit**. Use **SAVE AS PSU DEFAULT**
to make that default safe for your load. Never rely on this controller as the only protection for a battery.
Use a proper BMS and fusing.

---

## 5. What was tested

* Built in the Arduino IDE and run on an ESP32-2432S028R CYD driving a real **Flatpack2 48/2000 HE** over an
  SN65HVD230. Login, serial auto-detect, voltage setting, the live readings, the DISPLAY page and touch calibration
  all work. The status display stays steady; the earlier false OFFLINE flashes are fixed.
* The CYD was powered from the rectifier's output through a 48 V to 5 V buck converter. On the tested board,
  the three test pads on the back marked S1, S3 and S5 were 0 V, 5 V and 3.3 V. Feed 5 V to the 5 V pad (never
  the 3.3 V one), and **check yours with a meter first**, since CYD batches differ.
* **Current limit works.** Set to 57 V and 1 A with a 2.4 kW immersion heater element (20 Ω cold, **18 Ω hot**),
  the output came down and settled at **47.3 V measured (47 V on screen), with 2.3 A shown**. It took **about 15 s**
  to ramp down. It settled well above 1 A and well above the 43.5 V floor, which suggests a minimum effective
  limit of around 2 to 2.5 A.
* **A 2.5 A limit holds:** on the same element at 57 V, it settled at **48.9 V (external meter) with 2.5 A shown**,
  again taking several seconds to ramp down.
* **Ammeter check:** a series ammeter read **3.0 A** while the CYD showed **2.8 A**, so the rectifier reads about
  0.2 A low at that level. v1.4 adds `IOUT_OFFSET` (+0.20 A) to correct it. This is a single reading, so it isn't known
  yet whether the error is a fixed offset or a percentage. Check it at a higher current and adjust it if needed.
* **The current reading may be low.** With the element at 18 Ω hot, those two results work out at about 2.6 A and
  2.7 A, which is 0.2 to 0.3 A more than shown. The 50 Ω test below was low in the same direction. If that's right,
  the real current is a little above the limit you set. This rests on the resistance measurement, and a check with an
  ammeter in series is still to be done.
* The CYD's voltage reading (from the rectifier) is about **0.3 V below** an external meter at the load.
  v1.3 adds `VOUT_DISPLAY_OFFSET` (default +0.30 V, display only) to correct this.
* The rectifier follows a **voltage** setpoint change (57 V → 50 V) almost instantly after APPLY. That is the basis
  for the fast current limit option.
* An earlier 1 A test with a 3 Ω load delivered about 14 A. This is expected, because the rectifier won't go below
  about 43.5 V in constant current (see Known uncertainties). A low-resistance load sits at that floor: 3 Ω takes about 630 W,
  far more than a typical bench resistor bank.
* **Low-current test, inconclusive:** at 57 V into a nominal 50 Ω / 500 W dummy load, the output stayed at
  56.8–56.9 V and the display read 0.7–0.8 A. If the limit was about 1 A (the exact setting wasn't noted), working limiting would
  have pulled the voltage down, and 56.9 V into 50 Ω should be about 1.1 A. So this neither confirms the limit nor rules it out. It
  also suggests the rectifier's current reading **under-reads at low currents** (or the load isn't exactly
  50 Ω), so treat low-current readings with caution (see the current-reading note above). The LIMIT tag lit in this test only because
  of the old setpoint comparison, which v1.2 removes.
* **Not yet checked:** the long (60 s) walk-in variant, and the alarm/warning decoding with a real alarm present.

---

## 6. Safety ⚠️

* **Mains voltage (230 V AC) is on the rectifier's rear connector.** Make all connections with the unit
  unplugged. Use an enclosure or shelf so no live pin can be touched, and connect protective earth.
* **48–57 V at up to 41.7 A** can arc, weld, and start fires. Fuse the DC output close to the rectifier.
  Size cables for the current (≥ 6 mm² for the full 41 A). Use proper lugs.
* DC arcs don't self-extinguish like AC. Don't make or break the DC output under load.
* Output capacitors stay charged after power-off.
* **Battery charging:** set the CV voltage and current to the battery maker's figures. Lithium packs need a BMS.
  Remember the fail-safe behaviour above.
* The rectifier needs free airflow front to back. Watch the outlet temperature on the STATUS page.
* Test in this order: no load (check V with a multimeter) → small resistive load with a low current limit →
  your real load.

## Disclaimer

This is an independent hobby project. It is **not affiliated with, endorsed by, or supported by Eltek** (now part
of Delta Electronics). "Eltek" and "Flatpack2" are trademarks of their owners and are used here only to describe
the hardware this works with. The CAN protocol comes from community reverse engineering, not from an official
specification, and may be wrong or differ between firmware versions.

The software and these notes are provided **as is, without any warranty**, as set out in the licence. Working
on mains-powered equipment and high-current DC is dangerous. You use this project entirely at your own risk, and
you are responsible for the safety of your installation, including fusing, earthing, enclosures and battery
protection. If you are not competent to work with mains voltage, get someone who is.

## Acknowledgements

* **the6p4c** for the Flatpack2 CAN protocol notes: https://github.com/the6p4c/Flatpack2/blob/master/Protocol.md
* **neggles** for the flatpack2s2 protocol notes (setpoint frame layout, CC behaviour): https://github.com/neggles/flatpack2s2/blob/main/docs/Protocol.md
* The contributors to the endless-sphere.com thread "Ultra Compact 1800W charger + Eltek programming", who worked out
  the login and setpoint messages, including the current limit.
* The forum.arduino.cc thread "Eltek Flatpack2 CAN".
* **lovyan03** for [LovyanGFX](https://github.com/lovyan03/LovyanGFX), which drives the display and touch screen.
* The ESP32-2432S028R "Cheap Yellow Display" community, especially
  [witnessmenow/ESP32-Cheap-Yellow-Display](https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display), for the board's pinout.
* Written with the help of Claude (Anthropic).

## Licence

GPL-3.0 (see [LICENSE](LICENSE)). LovyanGFX is a separate library under its own licence (FreeBSD); it is not
bundled here.
