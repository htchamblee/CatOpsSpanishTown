# CatOps: Spanish Town

A 3D third-person stealth game prototype in C++17 and Vulkan. You play a stray kitten sneaking around North 8th Street in Spanish Town, Baton Rouge. She smokes.

> Her mother was "rescued" by a well-meaning neighbourhood cat lover. In the long run the kitten gets Mom back and stops the block from being bulldozed for a shopping mall. In this prototype she walks, sneaks, climbs, hides, carries a few tools, and smokes a cigarette.

There's no game engine. The game uses GLFW for the window and input, GLM for math, and a hand-written Vulkan 1.2 forward renderer. All the art is procedural placeholder geometry, so the repo has no asset files.

## Build on Rocky Linux 9

```bash
# Toolchain
sudo dnf install -y gcc-c++ cmake make pkgconf-pkg-config

# EPEL + CRB repositories (needed for glfw-devel and glm-devel)
sudo dnf install -y epel-release
sudo dnf config-manager --set-enabled crb

# Vulkan headers, loader, a driver, and a shader compiler
sudo dnf install -y vulkan-headers vulkan-loader-devel mesa-vulkan-drivers vulkan-tools glslang

# Window/input and math
sudo dnf install -y glfw-devel glm-devel

# Optional: validation layers for --validation
sudo dnf install -y vulkan-validation-layers
```

Older RHEL-family releases called the Vulkan development package `vulkan-devel`. If `vulkan-loader-devel` isn't found, install `vulkan-devel` instead.

NVIDIA users also need the proprietary driver, which includes its own Vulkan ICD. Check that Vulkan works with `vulkaninfo --summary`.

Then build:

```bash
git clone https://github.com/htchamblee/CatOpsSpanishTown.git
cd CatOpsSpanishTown
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j"$(nproc)"
./build/catops
```

Shaders: when `glslangValidator` (package `glslang`) is installed, CMake compiles `shaders/*.vert|frag` to SPIR-V at build time. Without it, CMake falls back to the pre-built SPIR-V headers in `shaders/prebuilt/`. If you edit a shader without glslang installed, regenerate those headers with:

```bash
glslangValidator -V --vn shader_world_vert -o shaders/prebuilt/world_vert.h shaders/world.vert
glslangValidator -V --vn shader_world_frag -o shaders/prebuilt/world_frag.h shaders/world.frag
```

Ubuntu/Debian equivalent, for reference: `sudo apt install build-essential cmake libvulkan-dev libglfw3-dev libglm-dev glslang-tools mesa-vulkan-drivers`.

### Command-line options

| Flag | Effect |
|---|---|
| `--1080` | 1920×1080 window (default is 1280×720) |
| `--fullscreen` | fullscreen on the primary monitor |
| `--validation` | enable `VK_LAYER_KHRONOS_validation` (also `CATOPS_VALIDATION=1`) |
| `--demo` | scripted attract mode that walks, sneaks, smokes, sprints, jumps and uses tools |
| `--frames N` | quit after N frames (for automated smoke tests) |
| `--spawn X Z YAW` | dev: start at street coordinates X, Z (metres) facing YAW degrees (0 = south, 90 = east) |
| env `CATOPS_NO_VSYNC=1` | mailbox/immediate present mode instead of FIFO |

## Controls

| Input | Action |
|---|---|
| **W A S D** | move (relative to camera) |
| **Mouse** | orbit camera |
| **Shift** | sprint (louder, more visible, builds adrenaline) |
| **Ctrl** (hold) / **C** (toggle) | sneak/crouch: slower, quieter, lower profile, fits under cars |
| **Space** | jump. Jump into a fence, porch rail or car to clamber up. Press it while pushing into a tree trunk to climb. |
| **E** | use the current tool |
| **Q** / **mouse wheel** | cycle tools |
| **F** | smoke a cigarette, whatever tool is selected |
| **F1** | toggle debug overlay |
| **F2** | toggle the high "map" camera for inspecting the block layout |
| **Esc** | release the mouse. Click to recapture, press Esc again to quit. |

While climbing, **W/S** moves up and down the trunk, **A/D** circles it, and **Space** kicks off. Climbing to the top puts you in the fork of the live oak, which is hidden inside the canopy.

**Wall press:** walk or sneak into a tall wall, fence or car for a moment and the cat flattens against it. Movement then slides along the surface. Pull away to let go.

## Things to try

- Spawn is on the east sidewalk near Spanish Town Rd. The yard next to you has a **pink flamingo flock**.
- The **live oak** in the grass strip right in front of you is climbable. Face the trunk and press Space.
- The **red sedan** at the curb: hold Ctrl and crawl underneath. Visibility drops to HIDDEN or CONCEALED.
- **Porches and houses are raised on piers.** You can hop up onto a porch (or take the steps), or crawl underneath one. Some houses have open piers you can sneak between.
- **Vacant lots** (west lot W-03 and east lot E-10) are full of tall grass. Sneak through it. W-03 has the developer's sign for "The Shoppes at Spanish Town".
- **Dirt/Soot/Ash:** soot makes you near-invisible against asphalt and shadows, ash matches the sidewalks, dirt matches fences and bark. Watch the CAMO % in the overlay.
- **Hairpin:** walk up a porch to a front door and press E.
- **F** to smoke.

## Stealth model

`Player::updateVisibility()` computes a visibility number. 0 means invisible and 1 means plainly visible in daylight. It's the product of:

| Factor | Multiplier |
|---|---|
| posture | crouch 0.5–0.6, walk 0.95, idle 0.85, sprint 1.35, airborne 1.2, smoking 1.05 |
| tall grass | 0.3 crouched / 0.55 standing |
| bush | 0.3 (bushes aren't solid, so you can push into them) |
| overhead cover (car, porch, house floor, porch roof) | 0.45 |
| tree shade | 0.8 |
| open sun | 1.1 |
| against a wall | 0.8 |
| camouflage | 1 − 0.45 × colour match between fur and backdrop (wall, grass, bush or ground) |
| stealth modifier (stat) | catnip ×1.3, high adrenaline up to ×1.3, "cool" ×0.9 |

Labels: **HIDDEN** < 0.2 ≤ **CONCEALED** < 0.45 ≤ **VISIBLE** < 0.8 ≤ **EXPOSED**.

Noise runs from 0 to 1: sneak ≈ 0.08, walk ≈ 0.3, sprint 0.9, hard landings spike it, and grass and bushes rustle. Nothing listens yet. Future NPC AI will read `Player::noise` and `Player::vis`.

## Tools

| Tool | Start | Effect |
|---|---|---|
| Cigarette | 5 | Sit, light up (lighter sparks), three drags with smoke puffs. Grants **COOL** for 30 s: adrenaline settles lower, stealth ×0.9, attack +5%. Moving after the light-up stubs it out early for a partial buff. |
| Catnip sachet | 2 | 15 s: adrenaline +35, speed ×1.3, attack +0.5, stealth worse (×1.3), green sparkles. |
| Toy mouse | 3 | Tossed along the camera direction as a bouncing projectile. Adrenaline −12. Walk over it to pick it back up. Will later be a distraction for AI. |
| Hairpin | ∞ | Placeholder lock-pick on porch doors (2.2 s animation, then the door is marked unlocked). |
| Dirt/Soot/Ash | 6 | Each use applies the next coat (dirt → soot → ash). Fur colour shifts for 75 s and fades back. |
| Scratching post | ∞ | Sharpen claws: banks +0.15 attack (max +0.6) for future combat. 4 s cooldown. |

Stats shown in the overlay: **Adrenaline** (0–100), **Speed ×**, **Attack ×**, **Stealth mod ×**, and **Noise**.

*Smoking is bad for cats. CatOps does not endorse feline tobacco use.*

## Code layout

```
CMakeLists.txt
shaders/world.vert, world.frag   one shader pair; procedural "textures" chosen by material id
shaders/prebuilt/*.h             SPIR-V fallback headers
src/main.cpp                     CLI options, entry point
src/game.{h,cpp}                 main loop, fixed-step update, input mapping, dynamic meshes, debug overlay
src/renderer.{h,cpp}             Vulkan: instance/device/swapchain, render pass, 3 pipelines, buffers
src/input.{h,cpp}                polled keyboard/mouse with edge detection
src/camera.{h,cpp}               third-person chase camera with collision
src/mesh.{h,cpp}                 vertex format + primitive builders (box, ellipsoid, cylinder, gable roof)
src/text.{h,cpp}                 5×7 bitmap font as quads (HUD and in-world signs)
src/world.{h,cpp}                N 8th Street layout, houses/trees/cars/fences/flamingos, collision and stealth queries
src/player.{h,cpp}               cat controller: movement, collision, jump/mantle, climbing, wall press, stats, visibility
src/cat_model.{h,cpp}            procedural low-poly cat and its animation poses
src/inventory.{h,cpp}            tools and what they do
src/effects.{h,cpp}              smoke/spark/dust particles, thrown toy mice
```

Rendering notes:

- Static world geometry (~600k vertices) is baked once into a device-local vertex buffer.
- The cat, particles and HUD are rebuilt every frame into a persistently mapped per-frame buffer.
- There are three pipelines: opaque, alpha-blended, and screen-space UI.
- Lighting is a directional sun plus hemispheric ambient, with Blinn specular on paint and glass, and distance fog.
- Culling is disabled and the shader flips back-facing normals, so the procedural geometry can be double-sided.
- There are no descriptor sets. Everything goes through 128 bytes of push constants.

Search the code for `FUTURE(` to find the hooks for later systems:

| Hook | Where |
|---|---|
| `FUTURE(NPCs/AI)`, `FUTURE(AI)` | `game.h`, `player.h` (noise), `effects.cpp` (toy-mouse landing noise), `inventory.cpp` |
| `FUTURE(COMBAT)` | `game.h`, `player.h` (`Stats::attackMult`, `storedAttackBonus`) |
| `FUTURE(ADOPTION)` | `game.h` (`GameState`), `world.cpp` (house interiors) |
| `FUTURE(COLLARS)` | `cat_model.h` (`CatAttachments::neck`), `inventory.cpp` |
| `FUTURE(MAP)` | `world.h` / `world.cpp` (parcel data, streaming the rest of Spanish Town) |
| `FUTURE(STORY)` | `game.h`, `world.cpp` (mall developer's sign) |
| `TODO(DAY/NIGHT)`, `TODO(TEXTURES)` | `world.frag`, `renderer.cpp` |

## Map accuracy: assumptions to replace with real data

North 8th Street runs north–south through Spanish Town, the historic district bounded by State Capitol Dr, N 5th St, N 9th St and North St. The demo covers N 8th from **Spanish Town Road** (north end, z = 0) to **North Street** (south end, z ≈ 280 m). Coordinates are +x east, +z south, in metres.

Surveyed parcel data wasn't available when this was built, so these are approximations, all documented in `src/world.h`:

- **Block length:** about 280 m, modelled as one continuous block. Any mid-block cross street or alley is omitted.
- **Lots:** 10.5–15 m frontage (about 35–50 ft) and about 32 m (about 105 ft) deep, generated from a fixed seed. House types are shotgun, camelback shotgun and Craftsman bungalow, all raised on piers.
- **Street section:** roadway about 9 m curb to curb with parking on both sides, then a 1.2 m grass strip and a 1.3 m sidewalk.
- **Distant Capitol:** the Louisiana State Capitol tower on the western skyline is a silhouette at an approximate bearing and distance.

These would improve the layout most:

1. A satellite or road-map screenshot of N 8th between Spanish Town Rd and North St, to check the block length and any cross streets or alleys.
2. Lot lines and which lots hold which house type (shotgun, camelback, bungalow, vacant), ideally from EBR parish GIS parcel data.
3. Notable real landmarks on that stretch worth modelling.

## Story context (not implemented)

A stray kitten with a death-before-domestication attitude. Her mother was taken in by a neighbourhood cat lover. Getting "adopted" will trigger an escape minigame, and collars of different grades will deter human capture attempts. The tone is dark but light-hearted: violent but not gory, with flamingos, Mardi Gras beads in the oaks, historic shotgun houses and porch culture. A developer, "Pelican State Development LLC", wants to turn the block into The Shoppes at Spanish Town.
