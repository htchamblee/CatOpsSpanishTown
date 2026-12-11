# Running CatOps: Spanish Town

## Quick start

```bash
cd CatOpsSpanishTown/build
./catops --1080
```

This opens a 1920x1080 window. Click inside to capture the mouse. Press **ESC** to release or quit.

## Low-resource mode

If your system is running other workloads, these flags reduce GPU/CPU pressure:

```bash
# Default 1280x720 window (leave off --1080) with a smaller particle pool
./catops --particles 300

# Limit to N frames for a quick smoke test
./catops --spawn 0 10 0 --frames 60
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
| `--particles N` | Limit particle pool to N (default 2000, use 200-500 for low-resource mode, 0 = no particles) |

### Spawn examples

```bash
# East sidewalk at 747's flamingo flock, by Spanish Town Rd (default)
./catops --1080

# Street centre, 10 m south of Spanish Town Rd
./catops --1080 --spawn 0 10 0

# Facing 720, the raised house with the long staircase
./catops --1080 --spawn 6 46 90

# Facing north, near North Street
./catops --1080 --spawn 0 215 180
```

## Controls

| Input | Action |
| --- | --- |
| **WASD** | Move (relative to camera) |
| **Mouse** | Look around (click to capture) |
| **Shift** | Toggle sprint (turns itself off when you stop moving). While crouched: lunge out with a speed burst |
| **Left click** | Claw swipe (90° arc, 1.2 m) |
| **Ctrl** (hold) | Crouch / sneak |
| **C** | Toggle crouch |
| **Space** | Jump; clamber onto a fence, porch edge or car you're pressed against; climb a tree trunk you're facing |
| **E** | Use current tool |
| **F** | Smoke (always available) |
| **Q** / **Mouse wheel** | Cycle tools |
| **F1** | Toggle debug overlay |
| **F2** | Cycle camera views (chase, high orbit, top-down map) |
| **ESC** | Release mouse / quit game |

## Debug overlay

Press **F1** to show/hide the overlay. It displays:

- FPS counter and position (metres, Z = metres south of Spanish Town Rd)
- Current state (IDLE, WALKING, SNEAKING, SPRINTING, CLIMBING, etc.), plus DOG BARKING when a dog has spotted you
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
- **Stuttering:** Run without `--1080` (the default 1280x720 window has less than half the pixels), and try `--particles 300`.

## Neighbourhood dogs

Two dogs guard the porches of W-05 (tan shepherd mix, red collar) and W-08 (black lab mix, blue collar) on the west side of N 8th.
- **Patrol**: pace the porch, pause to sniff, wag their tails
- **Alert**: within ~5 m (or right under their nose) they turn to face you, ears up, tail stiff, and bark
- **Flee**: they bolt, tail tucked, if you sprint past close by or make a lot of noise
- **Hiding**: they're too big to follow you under porches or parked cars
- **Combat**: left click swipes at them. Each dog has 30 health; damage = 10 × your attack stat × the dog's armour (0.6), shown as a floating number. A hit makes them flee. At zero health they're routed: they run off, lie low for 10 s, heal, then walk home up their front steps.

## Day/Night Cycle

A full day lasts 4 minutes (240 seconds); daytime and nighttime each last about 2 minutes. The game starts mid-morning.
The sun arcs east to west through dawn → day → dusk → night, and the street lamps on the west strip come on at dusk.

During `--demo` mode the cycle is paused at noon.

## Known limitations

- No shadow maps (blob shadows only)
- Stealth doesn't account for darkness yet (visibility is the same day and night)
- Dogs are the only NPCs; they don't chase or fight back yet, and have no real pathfinding
- No sound
- Invisible boundary walls at the map edges
