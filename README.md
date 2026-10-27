# Shooter - SMS/GG Game

A Sega Master System and Game Gear game featuring a controllable spaceship, fuel management system, and projectile mechanics. Built with z88dk and SMSlib.

**Platforms:** SEGA Master System, Game Gear

## What is z88dk?

z88dk is an open-source C/assembly toolchain for 8080 and Z80-family systems (including the Sega Master System and Game Gear). It includes compilers, assemblers, linkers, and platform libraries for building ROMs for many classic machines. See [z88dk.org](https://www.z88dk.org/).

## Install z88dk with Snap (Linux)

If you are using WSL, this also works in WSL environments where `snapd` is available.

Install the Snap package:

```sh
sudo snap install z88dk --edge
```

Create the recommended Snap aliases:

```sh
sudo snap alias z88dk.z88dk-appmake z88dk-appmake
sudo snap alias z88dk.z88dk-asmstyle z88dk-asmstyle
sudo snap alias z88dk.z88dk-dis z88dk-dis
sudo snap alias z88dk.z88dk-z80asm z88dk-z80asm
sudo snap alias z88dk.z88dk-zx0 z88dk-zx0
sudo snap alias z88dk.zcc zcc
```

Notes:
 - `zcc` is required for `make` / `make GG=1`.
 - `z88dk-appmake` and `z88dk-z80asm` are invoked by the z88dk build/link flow.
 - `z88dk-dis` is required for `make dis`.
 - A prebuilt Windows distribution is also available from the nightly builds: [nightly.z88dk.org](https://nightly.z88dk.org/).

## Gameplay Features

- **Sprite Control:** Move a multi-tile spaceship sprite around the screen using the D-pad
- **Double-Speed Mode:** Double-tap any directional input to enable fast movement (2x speed)
- **Fuel Management:** Fuel gradually depletes based on movement mode
  - Normal movement: 1 fuel per second
  - Double-speed movement: 3 fuel per second
  - Fuel meter displayed as 3-digit sprite-based counter in bottom right
- **Projectile System:** Fire up to 5 missiles at once; missiles persist and follow dynamic scrolling
- **Platform Features:**
  - SMS: Pause button support, Reset button support, full 256x192 screen
  - Game Gear: Smooth scrolling following sprite movement, 160x144 viewport

## Technical Highlights

This example demonstrates:
 - Compiling and linking with SMSlib and z88dk for both SMS and Game Gear
 - SMSlib subsystem initialization (`SMS_init`, `SMS_useFirstHalfTilesforSprites`, `SMS_autoSetUpTextRenderer`, etc.)
 - Linking z88dk interrupts to SMSlib ISRs (`add_raster_int(SMS_isr)`, `add_pause_int(SMS_nmi_isr)` — SMS only)
 - Multi-tile sprite animation and movement with coordinate clamping
 - Double-wide sprite management using metasprites
 - Sprite palette manipulation and dynamic updates
 - Text display using `printf`, `SMS_print`, and `SMS_printatXY`
 - Input handling and game state management
 - Platform-specific code paths (SMS vs. Game Gear)
 - Sprite tile reservation and custom tile loading from assets
 - Game Gear viewport offset handling and smooth scrolling

## Asset Pipeline

Game assets are created as PNG images and converted to SMS/GG binary format using `sms_converter.py`:
- Extracts or quantizes colors to SMS/GG palette format
- Splits images into deduplicated 8x8 tiles with optional mirroring
- Generates `.pal` (palette), `.tiles` (tileset), and `.map` (tilemap) binary files
- Supports both indexed and RGB PNG input
- Optional compression using z88dk-zx0

## Compilation

The included Makefile builds the game ROM and any required assets.

Ensure z88dk is in your path and the appropriate Snap aliases have been configured, if necessary.

### Building for SMS (default)

```sh
make
```

Produces `shooter.sms`.

### Building for Game Gear

```sh
make GG=1
```

Produces `shooter.gg`. This passes `-subtype=gamegear` and `-DTARGET_GG` to z88dk, selects
`zSMSlib_GG.lib`, and adjusts screen dimensions and the viewport tile/pixel offsets in the
source for the GG's 160×144 visible window.

### Make targets

| Target | Description |
|--------|-------------|
| `make` / `make all` | Build SMSlib (incrementally), then compile and link `shooter.sms` (intermediates in `obj-sms/`) |
| `make GG=1` | Build SMSlib (incrementally), then compile and link `shooter.gg` for Game Gear (intermediates in `obj-gg/`) |
| `make dis` | Disassemble the ROM using `z88dk-dis` and the generated map file (requires `z88dk-dis` in path) |
| `make run` | Build the ROM and launch it in the emulator (configured via `EMU` variable) |
| `make clean` | Remove `obj-sms/`, `obj-gg/` and the ROM, map and bin files |
| `make distclean` | Like `clean`, but also removes SMSlib's object files and libraries in `../devkitSMS/SMSlib/src` |

## Game Controls

- **D-Pad (Up/Down/Left/Right):** Move the spaceship around the screen
- **Double-Tap Direction:** Activate double-speed mode for faster movement and increased fuel burn
- **Button 1/2:** (Reserved for future features)
- **Pause Button:** Pause/resume game (SMS only)
- **Reset Button:** Soft-reset the game (SMS only)
