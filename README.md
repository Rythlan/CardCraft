# CardCraft

Voxel sandbox for the M5Stack Cardputer-Adv. Beta hobby project, inspired by `cave-mine-cardputer-alpha1` and rewritten for better performance.

> Note: `0.2.0b` and newer builds are faster — `0.2.0b` was nearly 2x faster than `0.1.0b`, worth updating if you're on an older build.

<p align="center">
  <img src="./images/cardcraft.jpg" width="600" alt="CardCraft running on Cardputer-Adv">
</p>

## Features

- 3D voxel rendering at 120x67, scaled 2x to 240x135 (dual-core raycasting + pipelined SPI transfer)
- 4-bit packed 64x40x64 world (48x40x48 legacy option via `M`)
- Procedural terrain, caves, trees, coal and sand
- Movement, collision, jumping, sprinting, block breaking and placing
- 8-slot hotbar, crosshair and targeted-face highlight
- Battery indicator, help overlay (`H`) and debug overlay (`G`)

## Controls

| Action | Key |
|---|---|
| Move forward | `E` or `W` |
| Move backward | `S` |
| Strafe left/right | `A` / `D` |
| Jump | `Space` or `J` |
| Sprint | `Fn` or `Opt` |
| Look up/down | `;` / `.` |
| Look left/right | `,` / `/` |
| Break block | `X` |
| Place block | `C` |
| Select hotbar slot | `1` - `8` |
| Cycle hotbar slot | `-` / `=` or `[` / `]` |
| Respawn | `R` |
| Help menu | `H` |
| Debug stats | `G` |
| World size menu | `M` |

## Build

Requires PlatformIO with the `espressif32` platform and `m5stack/M5Cardputer` 1.1.1.

```bash
pio run
pio run -t upload
```

Target: `m5stack-stamps3` (Cardputer-Adv), Arduino framework, 240 MHz, 8 MB partition table, no PSRAM.

## IntelliSense

VS Code uses Espressif clangd via `.clangd` and `.vscode/settings.json`. Run `pio run -t compiledb` after changing libraries.
