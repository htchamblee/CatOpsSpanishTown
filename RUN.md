# Running CatOps: Spanish Town

## Quick start

```bash
cd /home/chris/Projects/CatOpsSpanishTown/build
./catops --1080
```

This opens a 1920x1080 window. Click inside to capture the mouse. Press **ESC** to release or quit.

## Low-resource mode

Your system is running other workloads. These flags reduce GPU/CPU pressure:

```bash
# 720p, no sRGB post-processing (built-in), lighter world
./catops --1080

# Limit to N frames for a quick smoke test
./catops --1080 --spawn 0 10 0 --frames 60
```

## Command-line options

| Flag | Effect |
| --- | --- |
| `--1080` | 1920x1080 (default is 1280x720) |
| `--fullscreen` | Fullscreen on primary monitor |
| `--validation` | Enable Vulkan validation layers (slower) |
| `--demo` | Scripted attract mode (auto-plays) |
| `--frames N` | Close after N frames (headless testing) |
| `--spawn X Z YAW` | Place cat at (X, Z, street-level), face YAW degrees (0 = south) |
| `--particles N` | Limit particle pool to N (default 2000, use 200-500 for low-resource mode) |

### Spawn examples

```bash
# East sidewalk near Spanish Town Rd (default)
./catops --1080

# Street centre, 10 m south of Spanish Town Rd
./catops --1080 --spawn 0 10 0

# Near the back fence of the first lot on the east side
./catops --1080 --spawn 6 40 90

# Facing north, near North Street
./catops --1080 --spawn 0 165 180
```

## Controls

| Input | Action |
| --- | --- |
| **WASD** | Move (relative to camera) |
| **Mouse** | Look around (click to capture) |
| Shift (hold or toggle) | Sprint |
| **Ctrl** (hold) | Crouch / sneak |
| **C** | Toggle crouch |
| **Space** | Jump (or climb while facing a tree trunk) |
| **E** | Use current tool |
| **F** | Smoke (always available) |
| **Q** / **Mouse wheel** | Cycle tools |
| **F1** | Toggle debug overlay |
| **F2** | Cycle camera views (chase, high orbit, top-down map) |
| **ESC** | Release mouse / quit game |

## Debug overlay

Press **F1** to show/hide the overlay. It displays:

- FPS counter and position (metres, Z = metres south of Spanish Town Rd)
- Current state (IDLE, WALKING, SNEAKING, SPRINTING, CLIMBING, etc.)
- Adrenaline bar (0-100, high adrenaline = more visible)
- Visibility value (0 = invisible, 1 = fully visible) with modifiers
- Noise level and speed/attack/stealth modifiers
- Current tool and full inventory
- Active buffs (catnip, cool, fur camo, attack bonus)
- Context prompts ([E] PICK LOCK, [SPACE] CLIMB TREE, etc.)
- Control shortcuts at the bottom

## Troubleshooting

- **Window opens and closes immediately:** Check that a Vulkan driver is installed (`vulkaninfo` should list your GPU). If you have multiple GPUs, try running `./catops --validation` to see which device was selected.
- **Black screen:** Make sure you clicked inside the window to capture the mouse, then try pressing **F1** to toggle the overlay.
- **Stuttering:** Try `--1080` to reduce fill rate. The default 720p is already capped at 1280x720.

## NPC Stray Dogs

Two stray dogs patrol porches along N 8th Street.
- **Patrol**: walk back and forth, wag tail
- **Alert**: when you get close, they turn to face you (reddish tint)
- **Flee**: sprint away if you approach fast or are noisy
- **Bark**: random barks when you are within hearing range

## Day/Night Cycle
The full day cycle is 4 minutes (240 seconds). Daytime and nighttime each last ~2 minutes.

The game features a full day/night cycle (240 seconds per full day).
Sun arcs east to west through dawn → day → dusk → night.
Street lamps on the west strip glow brighter at dusk and night.

During `--demo` mode the cycle is paused at midday.

## Known limitations

- No shadow maps (blob shadows only)
- No day/night cycle (afternoon sun only)
- No NPCs or enemies yet
- Invisible boundary walls at the map edges
