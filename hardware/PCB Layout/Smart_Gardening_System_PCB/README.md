> [!WARNING]
> **Note on PCB Layout:** The single-sided PCB layout included in this repository was not entirely designed by me and has **not yet been physically fabricated or tested**. My actual working prototype was built on a **protoboard (perfboard)** with point-to-point wiring soldered on the back. Feel free to test the PCB layout and share feedback on whether it works stably!

# Smart Gardening System PCB (Single-sided, 176 × 140 mm)

## Printing and Toner Transfer
- `pcb_toner_transfer.pdf`: print at **100% / Actual size**, do NOT select "Fit to page", do NOT mirror.
  On paper, the text "NHOM08 EE3003" will appear mirrored; after transferring to copper, it should read left-to-right.
- Measure the border after printing: it must be exactly 176 × 140 mm.
- **Test-print on plain paper first**, then place the ESP32, relays, LM2596 modules, screw terminals, fuse holder, OLED, buttons, and buzzer on it to verify pin alignment.
- Drilling: component leads 1.0 mm; diodes/buttons 1.1 mm; relays (thick pins), screw terminals, fuse 1.3 mm; mounting holes 3.2 mm.
  The fuse holder has one extra 2.7 mm alignment hole (no copper).
  The 4 LM2596 pads are elongated: measure the module first and drill inside the pads accordingly.

## Bill of Materials
| Designator | Component | Qty |
|---|---|---|
| RL1–RL4 | SRD-05VDC-SL-C relay | 4 |
| Q1–Q5 | PN2222A TO-92 NPN transistor (do NOT buy P2N2222A due to reversed pinout) | 5 |
| D1–D5 | 1N4007 diode | 5 |
| R1–R5 | 1 kΩ 1/4 W resistor | 5 |
| R6–R10 | 10 kΩ 1/4 W resistor | 5 |
| J1–J5 | 2-pin screw terminal block, 5.08 mm pitch | 5 |
| F1 | 5×20 mm fuse holder (2 pins, 22.5 mm spacing) + 5 A fuse | 1 |
| U1, U2 | LM2596S buck module (43 × 21 mm) | 2 |
| ESP1 | ESP32 DevKitC (38-pin) + 2× 19-pin female headers | 1 |
| DS1 | 1.3" SH1106 OLED + 4-pin female header | 1 |
| SW1–SW3 | 6×6 mm tactile pushbuttons | 3 |
| BZ1 | 12 mm active 5 V buzzer, 7.6 mm pin spacing | 1 |
| J6, J7, J8 | Male pin headers (3-pin, 3-pin, 5-pin) | 1 set |

## Soldering (per `pcb_assembly_diagram.pdf`)
1. Solder the **13 jumper wires JP1–JP13** (bold lines on the diagram) first on the component side, using insulated wire.
2. Solder resistors, diodes (cathode band facing `K`), then transistors (`E B C` matching the silkscreen), then bulky components.
3. Reinforce the +12V rail and the 4 load output traces with extra solder.

## First Power-Up
1. Do NOT plug in the ESP32, OLED, or sensors yet. Apply 12 V with correct polarity (the board has NO reverse-polarity protection).
2. Adjust U1 to **5.0 V** and U2 to **3.3 V**, verifying with a multimeter.
3. Power off, then install the components. Do NOT connect USB while 12 V is applied (or disconnect the 5V pin when flashing).
4. Verify the OLED pin order is GND-VCC-SCL-SDA before plugging it in.
