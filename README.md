# Dino Tamagotschi

A little pet dinosaur for a 4-year-old, running on the **Waveshare RP2350-Touch-AMOLED-1.8**.
The screen is the dino's face. It hatches from an egg, gets hungry, wants to be petted,
listens and answers when you talk to it, gets angry when shaken, and grows up over the days.

![Faces](docs/faces.png)

## Flashing (no tools needed)

1. Hold the **BOOT** button on the board and plug it into a computer via USB-C.
2. A drive called `RP2350` appears.
3. Copy [`firmware/dino.uf2`](firmware/dino.uf2) onto it. The board restarts with the dino.

Then **set the clock** once (next section). Until then the dino uses the time the firmware
was built, which can be weeks or months off, so bedtime would be wrong.

## Setting the clock

The board has a battery-backed clock, so this is needed only once (and again if the clock
battery runs flat). Summer/winter time changes are handled automatically.

1. Plug the board in normally (do **not** hold BOOT).
2. Run `python3 tools/set_clock.py` from this folder. It sends the computer's local time.
   - Linux/macOS: no extra software needed. If it cannot open the port on Linux, add yourself
     to the `dialout`/`uucp` group or run it once with `sudo`.
   - Windows: `pip install pyserial`, then `python tools/set_clock.py COM5` (your COM port).

You can also type the command yourself in any serial monitor:
`T 2026-12-11 14:30:00` sets the local date and time, a plain `T` shows the clock.

The time zone is set in [`src/config.h`](src/config.h) (`UTC_OFFSET_MINUTES`, `EU_SUMMER_TIME`);
the default is Germany / central Europe.

## What the dino does

| Your child... | The dino... |
| --- | --- |
| taps the egg, strokes it, talks to it, rocks it | wobbles, cracks and finally **hatches** |
| talks to it | perks up, looks around, then looks at you and **answers with as many syllables** as it heard (copycat game) |
| makes a loud bang | jumps with surprise |
| claps 3 times or more | **dances** with star eyes and a little tune |
| strokes across the screen | closes its eyes happily, blushes, purrs, hearts float up |
| holds a finger still on it | heart eyes, a long hug |
| taps quickly 4 times | giggles (tickling) |
| taps its nose | goes cross-eyed ("boop"), sometimes sneezes |
| pokes an eye | "ouch!" and squints |
| taps its mouth | offers a snack |
| taps the food in the thought bubble | food flies into its mouth, chomp chomp, yummy |
| keeps feeding when it is full | says no thanks, and then burps |
| shakes it | spiral eyes, dizzy, then **angry** (red face, eyebrows, steam). Petting calms it down |
| tilts it | the eyes roll toward the floor; they also follow a finger |
| lays it face-down, then picks it up | "where are you?" ... **peekaboo!** |
| turns it upside down | "wheee" and giggles |
| rocks it gently | cuddles; at bedtime it plays a lullaby and falls asleep |
| leaves it alone | looks around, hums, calls for attention, eventually naps and dims the screen |

Buttons (for parents):
- **PWR**, short press: next volume step (off → quiet → normal → loud → off …).
  A speaker symbol shows the step and the dino says "boop" at the new volume.
  Holding PWR for several seconds still switches the board off.
- **BOOT**: one volume step quieter.
- The volume step is saved and kept after switching off.
- **Start over:** press PWR **5 times quickly** (at most 1 s apart). From the 2nd press, dots
  under the speaker symbol show the count; at 5 the dino becomes a fresh egg. The volume is set
  back to what it was before the presses, and the clock stays. Change or switch it off with
  `RESET_PRESSES` in `src/config.h`.

A small **microphone symbol** (top left) lights up while the dino hears something:
green when it is loud enough to react, grey when quieter.

Needs and rhythm:
- **Hunger** rises slowly (full to a bit hungry in about 2.5 hours while awake). When hungry,
  a thought bubble with food appears and it occasionally rumbles. It never gets sick and never
  dies; at worst it looks sad and sheds a tear.
- **Favourite food** changes every day. Feeding it the favourite gives stars and extra joy.
- **Bedtime** 19:30–07:00 by default: it yawns and sleeps with a dimmed screen, no unprompted
  sounds. Touching it at night only makes it open one eye.
- **Growing up**: egg → baby (big eyes, high voice) → kid (little fangs) → big dino
  (brows, more teeth, deeper voice). Needs care points *and* days (2 and 7 by default).
- Progress is saved in flash every 5 minutes and after feeding, so switching off is fine.
- A lightning bolt shows while charging, a small battery icon when it is below 15%.

All sounds are synthesised on the second CPU core, so no SD card or sound files are needed.

## Settings for parents

Everything you might want to change is in [`src/config.h`](src/config.h): time zone, bedtime, volume,
microphone sensitivity, skin colour, hunger speed, growth speed, shake sensitivity and the
motion-sensor axes.

## Building

Requires the Raspberry Pi Pico SDK 2.x and `arm-none-eabi-gcc`.
If the SDK's own `pioasm` fails to compile with a very new host GCC, point CMake at a prebuilt one
(for example `-Dpioasm_DIR=~/.pico-sdk/tools/2.1.1/pioasm` from the VS Code Pico extension).

```sh
export PICO_SDK_PATH=/path/to/pico-sdk
mkdir build && cd build
cmake .. && make -j
# copy build/dino.uf2 to the RP2350 drive
```

Face preview on a PC (renders all expressions to images):

```sh
gcc -O2 -Isrc tools/preview.c src/gfx.c src/face.c src/fx.c -lm -o preview && ./preview
```

## Hardware notes

- Both board revisions are supported and detected automatically from the touch controller:
  V1 (SH8601 display + FT3168 touch) and V2 (CO5300 display + CST820 touch).
- Uses the onboard ES8311 codec (speaker + microphone), QMI8658 motion sensor,
  PCF85063 clock and AXP2101 power chip. Battery: any 1S LiPo on the MX1.25 connector.
- **About "looking toward a sound":** the board has a single microphone, so it cannot tell
  where a sound comes from. The dino looks around searching and then looks at the child.

### Things to check on first start

These could not be tested without the real board and may need a small change in `src/config.h`:

1. **Motion axes:** if the eyes roll the wrong way when tilting, or face-down / upside-down are
   mixed up, adjust `IMU_AXIS_*` / `IMU_SIGN_*`. With `DEBUG_SERIAL 1` the values are printed
   over USB serial (any serial monitor, 115200 baud).
2. **Microphone sensitivity:** if it reacts to everything, raise `MIC_SENSITIVITY_X10`; if it
   ignores talking, lower it. The microphone symbol shows what it hears, and with `DEBUG_SERIAL 1`
   it prints `mic floor=… threshold=… peak=…` once a second: talking should push `peak` well
   above `threshold`. Set `SHOW_MIC_ICON 2` to also see when it is not listening (while it
   makes a sound itself).
3. **Clapping:** each recognised clap is printed over serial (`mic: clap 1 …`, then
   `mic: 3 clap(s) -> dance`). If claps are missed, lower `CLAP_SENSITIVITY_X10`; if other
   noises count as claps, raise it.
4. **Shake strength:** `SHAKE_SENSITIVITY_X10`.

## 3D-printed body

The dino's body is designed in FreeCAD and printed in three colours. All files are in the
repository root:

| File | Colour | Contents |
| --- | --- | --- |
| [`Dino.FCStd`](Dino.FCStd) | – | FreeCAD source with all parts, plus placeholders for the board and the battery |
| [`Zeit_1_Figur_und_Deckel_blau.3mf`](Zeit_1_Figur_und_Deckel_blau.3mf) | blue | body with head, tail and feet (about 110 × 76 × 163 mm), head cover, belly cover |
| [`Zeit_2_Bauch_gelb.3mf`](Zeit_2_Bauch_gelb.3mf) | yellow | oval belly plate (about 52 × 60 mm) |
| [`Zeit_3_Stacheln_dunkelblau.3mf`](Zeit_3_Stacheln_dunkelblau.3mf) | dark blue | three spikes for the top of the head (two small, one larger in the middle) |

The 3MF files contain only the shapes (in millimetres), no slicer settings, so choose layer
height, infill and supports in your slicer as usual.

How it fits together:
- **Head:** the board sits in the head with the display behind the front window. The
  **head cover** closes the head from the back (space for the board: 38 × 47 mm, 15.5 mm deep).
- **Belly:** the battery goes into the body behind the **belly cover**, which closes it from the
  back. There is room for a 1S LiPo of up to 34 × 10 × 50 mm (for example size 103450).
- **Belly plate and spikes:** the yellow belly plate goes on the front of the belly, the three
  spikes go in a row on top of the head.
- The default skin colour on the screen (`SKIN_R/G/B` in `src/config.h`) matches the blue print;
  change it there if you print in another colour.

## Credits and license

The low-level display, QSPI, codec, IMU and power-chip drivers in `src/drivers/waveshare` come
from Waveshare's [RP2350-Touch-AMOLED-1.8 examples](https://github.com/waveshareteam/RP2350-Touch-AMOLED-1.8)
(Apache License 2.0, see `src/drivers/waveshare/LICENSE-Waveshare-Apache-2.0`), with small
adaptations marked in the code. Everything else in this repository is new.
