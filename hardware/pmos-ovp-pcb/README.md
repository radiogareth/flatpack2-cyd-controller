# Single-sided PCB: PMOS output switch + over-voltage sense (v1.6 trial)

The circuit from [../../docs/v1.6-pmos-ovp-schematic.png](../../docs/v1.6-pmos-ovp-schematic.png) on a
**92 x 72 mm single-sided board**. Both versions are all through-hole, need no wire links, and have the same outline
and mounting holes. Tracks are 0.9 mm and gaps are at least 0.6 mm, so you can make it at home by toner transfer
or photo-etching. **Neither version has been built or tested yet.**

## Two versions: etch the right one

| Folder | Use it for | MOSFETs | Heavy wires |
|---|---|---|---|
| **[LID](LID/)** | Fitting **inside the Flatpack2 rear cover**, hung under the lid (the printed case) | Lying flat on a 3 mm aluminium plate along the top edge | Soldered straight into pads: OUT+ top left, DC+ IN lower left |
| **[UPRIGHT](UPRIGHT/)** | A board of its own, with a heatsink along the top edge | Standing upright | M4 bolts / ring lugs: OUT+ top left, DC+ IN right |

Every file name and the board's own silkscreen say **LID** or **UPRIGHT**.

### LID version

![LID version parts placement](LID/pmos-ovp-LID-parts-placement.png)

Made to fit the printed rear cover (from the case's 3D model, not yet test fitted):
* Parts side up, copper side down over the PTFE sheet. The **top edge faces the rear**. The left is the DC side,
  and the right half sits over the mains cover.
* The four M3 holes match the lid's posts (M3 x 8 nylon screws from the copper side). No part or pad is within
  5 mm of a hole centre.
* **10.9 mm height limit** on the parts side. Everything is under it: the MOSFETs on the plate come to about 8 mm, and the
  1 W resistor, opto and C1 are lower. Fit IC1 without a socket. Keep the solder joints under 2 mm high,
  especially over the mains side.
* **MOSFETs** lie flat, tabs down on a **3 mm aluminium plate at x 13 to 57 mm, from 2 mm past the top edge to 15 mm
  in** (dashed on the silkscreen), with an insulating pad and bush under each tab. The tabs are the output. Bend
  the legs down about 5 mm beyond the body so they drop into the row of pads.
* **Wires:** OUT+ solders into the pad at the top left, and DC+ IN into the pad at the lower left edge. Both pads take
  2.5 mm² wire (2.5 mm hole). J3 is four solder pads at the bottom left for the thin wires to the CYD.
* Bring the DC+ wire (under 5 mm across) from the supply's DC+ up round the left edge of the board, in front of
  the buck or over its top, not pressed against it.
* Leave **slack in the heavy wires** so the lid can lift off and lie beside the cover.
* Don't run any wire between the board and the PTFE sheet on the mains side (the right half of the board).

### UPRIGHT version

![UPRIGHT version parts placement](UPRIGHT/pmos-ovp-UPRIGHT-parts-placement.png)

The MOSFETs stand upright, with their tabs bolted to a heatsink along the top edge. J1 and J2 take M4 bolts and ring
lugs. J3 is a 2.54 mm header.

## Files (in each folder)

| File | What it is |
|---|---|
| `pmos-ovp-…-copper-1to1.pdf` | Copper pattern at 1:1 for toner transfer or a photo film. Print at **100 %**, **not mirrored**, and put the printed side against the copper. Measure the 50 mm scale bar before etching. Small white dots mark the drill centres. |
| `pmos-ovp-…-parts-placement.png` | Parts side, with the copper shown faintly underneath. |
| `pmos-ovp-…-gerbers.zip` | Gerbers (bottom copper, bottom solder mask, top silkscreen, outline) and an Excellon drill file, for a board house. Order as a **1-layer** board. |
| `make_pcb_….py` | The Python script that makes the files (needs shapely, matplotlib, Pillow). It also checks clearances, that every net is connected, and, for LID, the post and plate keep-outs. |

## Parts

| Ref | Part | Footprint / pitch | Drill |
|---|---|---|---|
| T1 | IXTP76P10T, 100 V P-channel MOSFET | TO-220 standing up, G D S | 1.2 mm |
| T2 | as T1, **optional** (over ~10 A) | as T1 | 1.2 mm |
| R1 | 220 Ω 0.25 W | 12.7 mm | 0.8 mm |
| R2 | 2k2 0.25 W | 10.16 mm | 0.8 mm |
| R3 | 6k8 **1 W** | 15.24 mm | 1.0 mm |
| R4, R5 | 22 Ω 0.25 W (R5 only with T2; R4 may be a wire link with T1 alone) | LID 17.78 mm, UPRIGHT 12.7 mm | 0.8 mm |
| R6 | 100k 1 % | 12.7 mm | 0.8 mm |
| R7 | 3k9 1 % | 10.16 mm | 0.8 mm |
| C1 | 10 nF ceramic | 5.08 mm | 0.8 mm |
| D1 | 12 V 0.5 W zener (BZX55C12 or similar), band towards the DC+ copper | 10.16 mm | 0.8 mm |
| IC1 | TLP785 GB or SFH617A-3 (not a PC817) | DIP-4. Pin 1 is at the **top left on LID** and the **bottom right on UPRIGHT** (dot on the silkscreen) | 0.8 mm |
| J1, J2 | LID: heavy wire soldered in. UPRIGHT: M4 bolt + ring lug | LID 6.5 mm pad, UPRIGHT 9 mm | LID 2.5 mm, UPRIGHT 4.3 mm |
| J3 | LID: 4 solder pads for wires. UPRIGHT: 4-pin 2.54 mm header | LID 3.5 mm, UPRIGHT 2.54 mm | 1.0 mm |
| | 4 x M3 mounting holes | | 3.2 mm |

**J3 to the CYD** (both versions): pin 1 = 3V3 (CN1), 2 = IO17 (blue LED pad), 3 = GND, 4 = IO35 (P3).

## Building notes

* **Heavy current.** The DC+ IN and OUT copper areas are 11 to 13 mm wide. On 35 µm (1 oz) copper that is good
  for roughly 15 A. For more, tin them heavily and solder a bare copper wire of 2.5 mm² or more along each one,
  from the terminal to the MOSFET legs. The Gerbers leave these areas free of solder mask for that.
* **Heatsink.** Both tabs are the drain, which is the **output**. Insulate each tab (pad and bush), or, on UPRIGHT
  only, use one shared heatsink with no insulators and treat it as live at the output voltage. In the LID version
  the plate sits just under the lid's exhaust slots; check the MOSFET temperature on a first run.
* The D1, R2 and R6 pads sit inside the DC+ copper. Use a hot iron, since the big copper area soaks up heat.
* **Freewheel diode (D2 on the drawing)**: fit it at the load, across an inductive load only. It is not on the board.
* The CYD's GND is DC-. The load's negative lead goes straight from the Flatpack2's DC- to the load; only the thin
  GND wire in J3 goes to this board.
* Check before power-up: before IC1 is fitted, the output must be off. With 3.3 V on J3 pin 1 and pin 2
  grounded, it must switch on.
