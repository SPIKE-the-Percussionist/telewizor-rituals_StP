# RITUALS StP

15 occult patterns for the Razmasynth Telewizor FR-4, a black-and-white video synth module for eurorack.

By SPIKE the Percussionist ([@SPIKE-the-Percussionist](https://github.com/SPIKE-the-Percussionist)). Telewizor hardware and original firmware by [Razmasynth](#credits).

![The title screen](images/title.png)

**[How to install](#how-to-install)**

**[Read the manual (PDF)](RITUALS_StP_manual.pdf)**: every pattern, and what CV, TRIG and FX do in it.

## The patterns

All fifteen patterns by [@SPIKE-the-Percussionist](https://github.com/SPIKE-the-Percussionist).

![All the patterns](images/patterns.png)

| | Pattern | What it does |
|---|---|---|
| 0 | **chaos star** | Eight broad arrows on a heavy round hub, turning slowly. This is the star from the title. |
| 1 | **your sigils** | 72 demonic sigils, each drawn by an unseen pen, in a fixed mixed order: 34 from SPIKE's drawings and 38 from SPIKE's sigil font. As CV rises, the odd and even rows pull apart into two ghosts, which breathe and close again. |
| 2 | **ritual circle** | A ring of runes turns one way, the star inside it the other. The seal in the middle beats slowly. |
| 3 | **moon, engraved** | The moon goes through its phases, drawn in fine lines like an old engraving. A trig brings a total eclipse, down to a thin ring. The moon then stays full for 2.5 seconds before the phases go on. |
| 4 | **ouroboros** | The snake that eats its own tail, scales and all. |
| 5 | **zodiac wheel** | The twelve signs turn while six planets wander inside. Two planets are joined by a line when they stand at 60, 90, 120 or 180 degrees to each other. |
| 6 | **chaos sphere** | The eight arrows of chaos in 3D, sticking out of a black globe. |
| 7 | **Dee's monad** | John Dee's Hieroglyphic Monad (1564), drawn stroke by stroke. Once it is finished, it turns in the dark. |
| 8 | **seal of truth** | After Dee's Sigillum Dei Aemeth: stars and heptagons turning in layers inside a ring of 40 ticks. |
| 9 | **sigil** | An unseen hand draws a seal nobody has ever seen: a new random one every time, some of them mirrored. Then the ink burns away and the next one starts. |
| 10 | **totality** | The sun goes black: a perfect dark disc with white fire streaming away from it. |
| 11 | **labyrinth** | Seven walls turn against each other round a dark centre, each with one opening. |
| 12 | **wheels within wheels** | Three great spiked rings turning inside each other. |
| 13 | **The Sword of Damocles** | The sword hangs point down over the circle, turning. |
| 14 | **moon, minimal** | The same moon as pattern 3, in solid white: phases, eclipses and all. |

## Files

| | |
|---|---|
| `RITUALS_StP.hex` | compiled and ready to upload |
| `SPIKE_Telewizor_Rituals/` | the full sketch, as it runs on my module |
| `RITUALS_StP_manual.pdf` | the manual |

## How to install

For the **Telewizor FR-4 Edition**. Not tested on the newer Telewizor 26'. You need a USB cable that fits the Arduino Nano on the module and carries data (some only charge).

> **First: rack power off. Then take the module out, and unplug the ribbon cable and every patch cable.** Never connect USB while the module has rack power. A patched cable can also make the upload fail.

### 1. Get ready

1. On this page, click **Code**, then **Download ZIP**, and unzip it.
2. Install the [Arduino IDE](https://www.arduino.cc/en/software) and open it.
3. In **Tools > Board > Boards Manager**, install **Arduino AVR Boards**.
4. In **Tools > Manage Libraries**, install **TVout** (1.0.2).

### 2. Connect the module

1. Plug the module into your computer by USB.
2. Choose **Tools > Board > Arduino AVR Boards > Arduino Nano**.
3. Choose **Tools > Processor > ATmega328P (Old Bootloader)**.
4. Choose the module in **Tools > Port**. Not sure which it is? It's the one that disappears when you unplug the cable.

### 3. Save the firmware that's on it now

Installing replaces the module's firmware, so make a copy first. This step uses `avrdude`, which comes with Arduino AVR Boards. It's in:

- **Mac:** `~/Library/Arduino15/packages/arduino/tools/avrdude/`
- **Windows:** `%LOCALAPPDATA%\Arduino15\packages\arduino\tools\avrdude\`

In there, open the version folder, then `bin`. Run it in a terminal, with your own port in place of `PORT`:

```
avrdude -c arduino -b 57600 -p atmega328p -P PORT -U flash:r:my_backup.hex:i
```

### 4. Install

1. In the Arduino IDE, open `SPIKE_Telewizor_Rituals/SPIKE_Telewizor_Rituals.ino`.
2. Click **Upload** (the arrow) and wait for it to say it's done.

Or skip the sketch and send the ready-made file with `avrdude`:

```
avrdude -c arduino -b 57600 -p atmega328p -P PORT -D -U flash:w:RITUALS_StP.hex:i
```

### 5. Put it back

Unplug USB **first**. Then reconnect the ribbon cable, the same way round as before, and turn the rack on. **MENU** steps through the patterns, and the module remembers the last one.

### If it doesn't work

- **"not in sync" or it can't connect:** check that every patch cable is out, then try the other bootloader: **ATmega328P** in the IDE, or `-b 115200` with `avrdude`.
- **No port shows up:** try another USB cable. Some Nano copies also need a CH340 driver.
- **The picture stays inverted, or MENU acts up:** your buttons are wired the other way. Change `#define FR4_BUTTONS 1` to `0` in the sketch and upload it again. The `.hex` is the `1` version.

## Building from the command line

```
arduino-cli compile -b arduino:avr:nano SPIKE_Telewizor_Rituals
```

30534 / 30720 bytes of flash, 402 bytes of RAM globals.

## Credits

- **Telewizor** hardware and original firmware: Razmasynth, (c) Benoit Bender & Kévin Tkac 2016/2026
- **TVout** library: (c) 2010 Myles Metzer, MIT-style licence (not included here)
- **The 72 sigils**: SPIKE the Percussionist

## Licence

Shared with Razmasynth's permission under [Creative Commons Attribution 4.0 (CC BY 4.0)](https://creativecommons.org/licenses/by/4.0/): use it, change it and share it, as long as you give credit and say what you changed. Credit line:

> Telewizor by Razmasynth (Benoit Bender & Kévin Tkac), patterns by SPIKE the Percussionist

**The 72 sigils** are free to use too, in anything you make, with this credit:

> Sigils by SPIKE the Percussionist
