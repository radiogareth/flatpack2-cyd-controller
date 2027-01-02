# Single-sided PCB: PMOS output switch + over-voltage sense (v1.6 trial)

The circuit from [../../docs/v1.6-pmos-ovp-schematic.png](../../docs/v1.6-pmos-ovp-schematic.png) on a
**92 x 72 mm single-sided board**, all through-hole, with no wire links. Tracks are 0.9 mm and gaps at least
0.6 mm, so it can be made at home by toner transfer or photo-etching. **Not yet built or tested.**

![Parts placement](pcb-parts-placement.png)

| File | What it is |
|---|---|
| `pcb-copper-1to1.pdf` | Copper pattern at 1:1 for toner transfer or a photo film. Print at **100 %**, **not mirrored**, and put the printed side against the copper. Measure the 50 mm scale bar before etching. Small white dots mark the drill centres. |
| `pcb-parts-placement.png` | Parts side, with the copper shown faintly underneath. |
| `pmos-ovp-pcb-gerbers.zip` | Gerbers (bottom copper, bottom solder mask, top silkscreen, outline) and an Excellon drill file, for a board house. Order it as a **1-layer** board. |
| `pcb.py` | The Python script that makes all of the above (needs shapely, matplotlib, Pillow). It also checks clearances and that every net is connected. |

## Parts

| Ref | Part | Footprint / pitch | Drill |
|---|---|---|---|
| T1 | IXTP76P10T, 100 V P-channel MOSFET | TO-220 standing up, G D S | 1.2 mm |
| T2 | as T1, **optional** (over ~10 A) | as T1 | 1.2 mm |
| R1 | 220 Ω 0.25 W | 12.7 mm | 0.8 mm |
| R2 | 2k2 0.25 W | 10.16 mm | 0.8 mm |
| R3 | 6k8 **1 W** | 15.24 mm | 1.0 mm |
| R4, R5 | 22 Ω 0.25 W (R5 only with T2; R4 may be a wire link with T1 alone) | 12.7 mm | 0.8 mm |
| R6 | 100k 1 % | 12.7 mm | 0.8 mm |
| R7 | 3k9 1 % | 10.16 mm | 0.8 mm |
| C1 | 10 nF ceramic | 5.08 mm | 0.8 mm |
| D1 | 12 V 0.5 W zener (BZX55C12 or similar), band towards the DC+ copper | 10.16 mm | 0.8 mm |
| IC1 | TLP785 GB or SFH617A-3 (not a PC817) | DIP-4, **pin 1 at the bottom right** (dot on the silkscreen) | 0.8 mm |
| J1, J2 | M4 bolt + ring lug, or solder the heavy wire straight on | 9 mm pad | 4.3 mm |
| J3 | 4-pin 2.54 mm header or JST, to the CYD | 2.54 mm | 1.0 mm |
| | 4 x M3 mounting holes | | 3.2 mm |

**J3 to the CYD:** pin 1 = 3V3 (CN1), 2 = IO17 (blue LED pad), 3 = GND, 4 = IO35 (P3).

## Building notes

* **Heavy current.** The DC+ IN and OUT copper areas are 11 to 13 mm wide. On 35 µm (1 oz) copper that is good
  for roughly 15 A. For more, tin them heavily and solder a bare copper wire of 2.5 mm² or more along each one,
  from the terminal to the MOSFET legs. The Gerbers leave these areas free of solder mask for that.
* **Heatsink.** T1 and T2 stand up with their tabs towards the top edge, and bolt to a heatsink running along
  that edge. Both tabs are the drain, which is the **output**, so either insulate each tab (pad and bush), or
  use one shared heatsink with no insulators and treat the whole heatsink as live at the output voltage.
* The D1, R2 and R6 pads sit inside the DC+ copper. Use a hot iron, since the big copper area soaks up heat.
* **Freewheel diode (D2 on the drawing)**: fit it at the load, across an inductive load only. It is not on the board.
* The CYD's GND is DC-. The load's negative lead goes straight from the Flatpack2's DC- to the load; only the thin
  GND wire in J3 goes to this board.
* Check before power-up: with IC1 out of its socket, the output must be off. With 3.3 V on J3 pin 1 and pin 2
  grounded, it must switch on.
