# CAD and 3D printing files

The FocusDesk enclosure is two 3D-printed halves (the front shell and the back cover) plus a knob. The final version is v4, which is 120 x 136.5 x 48 mm. It's taller than v3 so the HC-SR04 sensor fits below the LED ring.

## What's in this folder

- `front-view-drawing.png` is the front view with every hole and position in mm.
- `print-stl/front_shell_face-down.stl` is the front shell, already turned for printing with the face on the plate.
- `print-stl/back_cover_outside-down.stl` is the back cover, with the outside on the plate.
- `print-stl/knob_top-down.stl` is the knob, with the top on the plate.
- `bambu/FocusDesk-all-parts.3mf` has all three parts on one plate, for a 256 x 256 bed. It opens in Bambu Studio.
- `bambu/FocusDesk-front-shell.3mf`, `-back-cover.3mf` and `-knob.3mf` have one part per file, for smaller beds.
- `fusion/FocusDesk-all-parts.f3d` is the full Fusion 360 design with all three parts.
- `fusion/FocusDesk-front-shell.f3d`, `-back-cover.f3d` and `-knob.f3d` are each part on its own in Fusion 360.

## Design notes

- The LED ring sits 6.5 mm behind the face and glows through a thin zone. The display sits behind a 0.6 mm skin, so the digits only show when they are lit, which is called a dead front.
- The knob, SKIP and BREAKS are on top, so pressing them pushes the case into the desk instead of tipping it.
- The USB-C cable comes in through a 16 x 11 mm opening in the left side and plugs straight into the XIAO.
- The model has 2.5 mm screw holes sized for M3 screws (no heat-set inserts), but the finished build never used screws. The halves are a snug fit, held closed with tape.
- It's designed to print without supports, with 45 degree chamfers and slopes under the overhangs.

## Older versions

The earlier enclosure versions (square box, round disc, and the v3 "Halo" for the PIR sensor) are shown in `assets/images/` as files 02 to 04.
