# CatOps: Spanish Town

A 3D third-person stealth game prototype in C++17 and Vulkan. You play a stray kitten sneaking around Spanish Town, Baton Rouge's oldest neighbourhood. The map runs from N 5th St to N 9th St and from State Capitol Dr to North St, with Spanish Town Rd west to N 3rd, plus the State Capitol grounds and the south shore of Capitol Lake. She smokes.

> Her mother was "rescued" by a well-meaning neighbourhood cat lover. In the long run the kitten gets Mom back and stops the block from being bulldozed for a shopping mall. In this prototype she walks, sneaks, climbs, hides, carries a few tools, and smokes a cigarette.

There's no game engine. The game uses GLFW for the window and input, GLM for math, and a hand-written Vulkan 1.2 forward renderer. All the art is procedural placeholder geometry, so the repo has no asset files. Street and building layout outside N 8th Street comes from OpenStreetMap (© OpenStreetMap contributors, ODbL).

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
| `--particles N` | cap the particle pool at N (default 2000; 200–500 for slow machines, 0 turns particles off) |
| `--spawn X Z YAW` | dev: start at street coordinates X, Z (metres) facing YAW degrees (0 = south, 90 = east) |
| `--time T` | dev: start at time of day T (0–1; 0 is midnight, 0.5 noon) |
| `--bike` | dev: start on the dirt bike |
| env `CATOPS_NO_VSYNC=1` | mailbox/immediate present mode instead of FIFO |

## Controls

| Input | Action |
|---|---|
| **W A S D** | move (relative to camera) |
| **Mouse** | orbit camera |
| **Shift** | toggle sprint (louder, more visible, builds adrenaline). It stays on until you press Shift again or crouch. Pressed while crouched: **lunge** out of the crouch with a burst of speed. |
| **Left click** | claw swat (alternating paws) at anything in a 90° arc up to 1.2 m in front of the cat |
| **Ctrl** (hold) / **C** (toggle) | sneak/crouch: slower, quieter, lower profile, fits under cars |
| **Space** | jump. Pressed against a fence, porch edge or car, the cat clambers straight up onto it (up to about 1.15 m). Pressed against a tree trunk, she starts climbing. |
| **E** | use the current tool |
| **Q** / **mouse wheel** | cycle tools |
| **F** | smoke a cigarette, whatever tool is selected |
| **B** | dirt bike: summon it and hop on, hop off (it stays parked), or climb back on when you're next to it |
| **F1** | toggle debug overlay |
| **F2** | cycle cameras: chase → high orbit → near top-down map of the whole block |
| **Esc** | release the mouse. Click to recapture, press Esc again to quit. |

While climbing, **W/S** moves up and down the trunk, **A/D** circles it, and **Space** kicks off. Climbing to the top puts you in the fork of the live oak, which is hidden inside the canopy.

**Dirt bike:** a cat-sized pit bike for getting around the map quickly, mostly for testing and inspecting the map. **W** is throttle, **S** brakes (and reverses once stopped), **A/D** steer, **Shift** boosts from 15 to 30 m/s, **Space** hops, and holding the **left mouse button** pulls a wheelie: the front wheel comes up once it is rolling, and the bike balances on the back tyre (steering goes light) until you let go and the front drops. It rolls up curbs and single steps (even the Capitol's 48), and walls and the lake stop it. It is loud: dogs and skittish cats hear it coming. `Game::bikeUnlocked_` gates it, ready to become a secret unlock later.

**Wall press:** walk or sneak into a tall wall, fence or car for a moment and the cat flattens against it. Movement then slides along the surface. Pull away to let go.

## Things to try

- Spawn is on the east sidewalk of N 8th, just south of Spanish Town Rd, in front of **747** and its flamingo flock. Turn around for the corner: the red **"N. Eighth / Spanish Town"** street sign, the stop sign and ONE WAY.
- The **live oak** across the street (west grass strip) is climbable, like every live oak. Face the trunk and press Space.
- **720** further south is raised a full storey; climb its long front staircase.
- **Parked cars** line the east curb (8th is one-way northbound). Hold Ctrl and crawl underneath one; visibility drops to CONCEALED.
- **Porches and houses are raised on piers.** You can hop up onto a porch (or take the steps), or crawl underneath one. Some houses have open piers you can sneak between.
- The **vacant lot at 624** (east side, near North St) is mowed at the front and overgrown at the back. It has a FOR SALE sign and the developer's sign for "The Shoppes at Spanish Town".
- Explore the back: **Bungalow Ln** behind the west-side houses (with its own cottages), and the back yards between the 8th and 9th Street houses. Low fences and gaps let you through; tall privacy fences don't.
- Go beyond the block: cross **Spanish Town Rd** to the houses on Costello Ln and Lakeland Dr, follow **Lucilla Ln** west from Bungalow Ln to N 7th, or head over to **N 5th** for Capitol View and the parking deck stairs, then west along Spanish Town Rd to the walk up to the Capitol. `--spawn -144.7 40 0` drops you on N 7th.
- Meet the neighbours (there are 29 stray cats about): **Praline** (cream, friendly) hangs around the yards just south of the spawn. **Boudreaux** (big grey tabby) guards Bungalow Ln behind the west-side houses; don't get in his face. Miss Maye's black cats live across the street at 721.
- Press **B** and take the dirt bike to the Capitol: north up N 8th to Lakeland Dr, west to N 5th, north to State Capitol Dr, then west and up the 48 front steps.
- Head north-west to the **State Capitol**: cross State Capitol Dr, climb the 48 front steps, visit Huey Long's grave in the garden, or follow the paths through the oaks to the Capitol Lake shore. `--spawn -490 -150 180` stands in the garden facing the Capitol; add `--time 0.02` to see the grounds lit at night.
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

Noise runs from 0 to 1: sneak ≈ 0.08, walk ≈ 0.3, sprint 0.9, hard landings spike it, and grass and bushes rustle. The dogs react to noise and speed (see below); future AI will also read `Player::vis`.

## Dogs, combat and time of day

- **Dogs.** Two neighbourhood dogs guard the porches of W-05 (tan shepherd mix) and W-08 (black lab mix). They pace their porch, sniff, and bark at the cat when she comes within about 5 m. They bolt if she sprints past close by or makes a lot of noise. They're too big to follow her under porches or cars. After running off, they walk back home up the front steps.
- **Combat.** Left click swipes at dogs in front of the cat. Damage is 10 × the attack stat × the dog's armour, shown as a floating number. Each dog has 30 health; a hit makes it flee. At zero it's routed: it runs off, lies low for a while, then heals and goes home.
- **Neighbourhood cats.** Twenty-nine grown strays live around the map, each with its own coat and temper. They wander near home, loaf, groom and nap. Sixteen live on their own patch; the rest live in colonies:
  - **Miss Maye's black cats** around her house at 721 N 8th. Café Noir and Molasses (friendly) loaf in the front yard, Bayou (skittish) keeps to the side yard, and Cast Iron (a big territorial tom) and Blackberry (skittish) hold the back yard.
  - **The Capitol Grocery's cats**, behind the store and under the raised house next door: Po-Boy (ginger) and Hushpuppy (buff), both friendly, Cracklin (a skittish tortie) and Boudin, the store's territorial tom.
  - **The Capitol cats**, in the shrubs along the Capitol's east side and round the back: Kingfish (a grey-and-white territorial tom), Filibuster (friendly, orange and white), and Quorum and Veto (skittish).
  - **Friendly** cats (Praline by the spawn, Satsuma the orange tabby down on lower N 8th, Beignet on N 7th, Tasso the seal-point on lower N 7th, Lagniappe the calico on University Walk, Choupi in the Capitol garden) come over, sit and bump heads with you, but a sprinting kitten scares them.
  - **Skittish** ones (Marie Laveau in Seventh Street Park, Sazerac on Lucilla Ln, Chicory on N 8th above Spanish Town Rd, Zydeco the black-and-white under the N 6th porches, Mirliton on N 5th, Gris-Gris in Veterans park) watch from a distance and bolt if you get close or loud.
  - **Territorial** toms (Boudreaux on Bungalow Ln, Thibodeaux on N 9th, Roux on Costello Ln, Huey by the Long memorial) puff up and hiss, and swat you away if you get in their face.
  - How far off they notice you depends on your visibility and noise, so sneaking up works.
  - Swat a friendly cat and it bolts and holds a grudge for 30 s. Swat a tom and he swats straight back.
  - All of them run from the dogs.
  - **They eat Miss Maye's kibble too.** A hungry cat that smells a pile within 100 m walks over, working its way round houses and fences, and crouches over it for about 9 s, licking it down. Then it washes up and wanders home. It won't be hungry again for 4 to 7 minutes. Praline, Satsuma, Chicory, Boudreaux, Thibodeaux and Sazerac live close enough to N 8th to come. So do Miss Maye's black cats once they've had their breakfast. Between them they eat a good share of each morning's piles, so don't dawdle. A friendly cat keeps eating with you right beside it, a skittish one still bolts if you crowd it, and Boudreaux hisses you off his pile. If you eat a pile a cat is walking to, it has to find another.
- **People.** In the daytime people stroll the sidewalks: walkers, joggers and phone-gazers in all sorts of shirts, shorts, skirts, caps and sun hats. They keep to the right, turn at corners, cross at the crosswalks and stop now and then to look about or check their phones. As the sun goes down they head home, and after dark the streets are empty. New people only turn up, and leaving people only vanish, out of the camera's sight (or out in the dark). The overlay shows how many are out.
  - Most people pay a stray kitten no mind beyond a glance, and they step round her rather than tread on her.
  - **Cat lovers** who spot her crouch down and coax: "Here kitty-kitty!" Walk up to one and they reach for you, and if you're still within reach they scoop you up. You twist free and drop to the sidewalk, but keep your distance. Like the cats, how soon they spot you depends on your visibility.
  - **Miss Maye** at 721 N 8th (the green shotgun under the big oak) feeds the strays. Every morning at about 7:30 (clock 0.31) she comes out in her sun hat with a bag of kibble, crosses N 8th at Spanish Town Rd and walks south down the east sidewalk, setting down a little pile of kibble every 20 m (eleven of them). Before that, at the bottom of her porch steps, she shakes the bag and scatters five handfuls either side of her front walk for her own black cats. Every cat within 30 m wakes up hungry and comes running (the kitten can join in). Then she crosses at North St and walks home up the west side. She says hello if she sees you. Swat her and she just laughs. A pile she finds still uneaten the next day doesn't get topped up. `--spawn -7.6 40.2 8 --time 0.3055` watches the porch feeding from inside her front yard.
  - **Kibble.** Walk over a pile to wolf it down: **FED** for 60 s a pile (less for a pile a cat has started on; up to 3 minutes), speed ×1.1 and attack +0.1.
  - Swat someone and they say "Ow! Bad kitty!" and hurry off. They won't try to pet you again. Sprint (or ride) past close by and they jump out of your way.
- **Day and night.** A full day lasts 16 minutes, starting mid-morning (`--demo` is frozen at noon). Street lights come on at dusk all over the neighbourhood: cobra heads on the utility poles of N 8th, N 7th, N 5th and Spanish Town Rd, galvanised street-light poles every 36 m or so down every other street with a grass strip, and lamp posts along the Capitol grounds' roads and paths.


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
src/renderer.{h,cpp}             Vulkan: instance/device/swapchain, render pass, 3 pipelines, buffers, per-frame street-lamp uniform buffer
src/input.{h,cpp}                polled keyboard/mouse with edge detection
src/camera.{h,cpp}               third-person chase camera with collision
src/mesh.{h,cpp}                 vertex format + primitive builders (box, ellipsoid, cylinder, gable roof)
src/scene.{h,cpp}                static scene packing (chunks, index buffer, instances) and per-frame culling
src/text.{h,cpp}                 5×7 bitmap font as quads (HUD and in-world signs)
src/neighborhood.cpp             the rest of Spanish Town from OpenStreetMap: street-grid ground, houses, civic blocks, parks, signs, boundaries; N 7th and N 5th Street View overrides (Capitol View, 898, the parking deck)
src/osm_spanishtown.inc          generated by tools/osm_to_world.py (streets, footprints, parks, parking)
src/west_end.cpp                 Spanish Town Rd's Street View walks, N 3rd to N 9th: the Capitol walk, museum lot, pavilion and N 4th towers; the 555 townhouses, carport office and 615 apartments; 740's screened porch, 749's loggias, 825's garage; banana, palm, magnolia, conifer, wreath-lamp, bench, bin and traffic-signal builders
src/grocery.cpp                  the Capitol Grocery at N 7th and Spanish Town Rd: shop front, patio, round sign and the interior seen through its glass
src/people.{h,cpp}               daytime pedestrians: the sidewalk graph (corners and crosswalks), walking, coaxing and scooping, the low-poly human model with leg IK; Miss Maye's kibble round and the food piles
src/capitol.cpp                  the State Capitol, its grounds (roads, paths, parks, monuments, outbuildings) and the Capitol Lake shore
src/osm_capitol.inc              generated by tools/osm_to_world.py (Capitol grounds polylines, lake triangles and colliders)
src/world_common.h               palette and helpers shared by world.cpp and neighborhood.cpp
tools/osm_to_world.py            OpenStreetMap extract -> straightened game-coordinate data
src/world.{h,cpp}                N 8th Street layout, houses/trees/cars/fences/flamingos, spatial grid for collision and stealth queries
src/player.{h,cpp}               cat controller: movement, collision, jump/mantle, climbing, wall press, stats, visibility
src/cat_model.{h,cpp}            procedural low-poly cat and its animation poses
src/inventory.{h,cpp}            tools and what they do
src/effects.{h,cpp}              smoke/spark/dust particles, thrown toy mice, floating damage numbers
src/npc.{h,cpp}                  the dogs: model, porch patrol, barking, fleeing, combat
src/cats.{h,cpp}                 the neighbourhood cats: homes, tempers, wander/loaf/groom/nap, greet, hiss, swat, flee, eat (grid A* to the kibble and home); single strays and colonies
src/bike.{h,cpp}                 the cat-sized dirt bike: handling, collision, model
```

Rendering notes:

- The static world is packed once at load (`scene.cpp`) into device-local vertex, index and instance buffers:
  - Unique geometry (houses, streets) is split into 32 m chunks. Each chunk has a bounding box and is frustum-culled every frame.
  - Repeated props are instanced: live oaks (4 variants), crape myrtles, bushes, flamingos, cars, and most plain boxes (pickets, posts, slats, rails, steps). Each instance carries a model matrix and a tint. The vertex shader replaces pure-white vertex colours with the tint, so one car model covers every paint colour.
  - Fence pickets, grass blades, sign text and other small props sit in a *detail* layer that is drawn only within 70 m of the camera.
  - Identical vertices are merged behind a 32-bit index buffer. The block is about 124k unique vertices plus about 5.3k instances, where the old flat buffer held about 768k vertices.
  - The overlay's `SCENE` line shows visible chunks, draw calls, instances and triangles.
- Collision, support-height, raycast and stealth-zone queries use an 8 m uniform grid, so a query only tests the boxes near it. A player-and-dogs physics step went from about 17 µs to under 1 µs.
- Tree, bush and car variants are picked from a hash of their position. They still consume the same layout random numbers as before instancing, so fences, porch sides and roof colours don't reshuffle.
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
| `FUTURE(MAP)` | `neighborhood.cpp` (`buildBoundaries`: downtown south of the Capitol and the lake's north shore) |
| `FUTURE(STORY)` | `game.h`, `world.cpp` (mall developer's sign) |
| `TODO(DAY/NIGHT)`, `TODO(TEXTURES)` | `world.frag`, `renderer.cpp` |

## Map layout

Building footprints are traced from a Google Maps road map and satellite view. House styles, colours, fences, parked cars and street furniture come from a 35-frame Street View walk of the block (February 2025 imagery). Every parcel is one row in the `kParcels` table at the top of `src/world.cpp`.

The Street View camera GPS positions set the scale: 0.2574 m per map pixel (Google zoom 19 at this latitude). They also let each 8th Street house be matched to its footprint from the camera's position and heading. Footprints in the table are stored in the original "map metres" and multiplied by `kMapScale` at build time.

Coordinates are +x east, +z south, in metres. N 8th's centreline is x = 0, Spanish Town Rd is z = 0 and North St is z = 228.

| Feature | As modelled |
|---|---|
| Block length (Spanish Town Rd → North St) | about 228 m, with no cross street on 8th |
| N 8th | 7 m curb to curb, one-way northbound, parking on the east side only, 1.6 m grass strip and 1.3 m sidewalk each side. Wooden utility poles and overhead lines run down the west side, with cobra-head street lights on four of them and a mid-block ONE WAY sign. |
| West side | about 17 houses backing onto **Bungalow Ln** (x ≈ −50), which has its own rear cottages (712A, 664, 634…). Lucilla Ln branches west off the lane. |
| East side | 8th-facing houses back onto 9th-facing houses along a mid-block fence line at x ≈ 46. **N 9th St** (x ≈ 78.5) is one-way southbound. |
| East of 9th | a wooded strip, then **I-110** with Spanish Town Rd and North St bridging over it |
| Playable area | all of Spanish Town (the far sidewalk of N 5th to the far sidewalk of N 9th, State Capitol Dr to North St), Spanish Town Rd west to N 3rd with the museum lot and pavilion south of it (to z = 52), plus the Capitol grounds west to x = −612 and north to the lake shore or z = −472 |

Landmarks you can find, north to south:

| Where | What |
|---|---|
| East side, at Spanish Town Rd | **747**, a grey-blue Craftsman with a white porch rail and a flock of about 15 pink flamingos; then the brick apartments at **742** |
| East side | a concrete parking lot between 742 and 720; **720**, raised a storey over a stucco garage, with its stairs on the north side between stepped stucco cheek walls (the flat caps are a cat sunbathing spot, and you can hop up them); **716**, a dormered Craftsman with a terracotta roof |
| West side | the cream raised corner house; a light-blue two-storey; **721**, green with iron railings, under the biggest live oak |
| Mid-block | the red two-storey with galleries (W-07); the grey-green front-gabled house with red trim (W-08); the yellow house behind its wooden fence |
| East side, mid-block | a second brick apartment block with a concrete front lot; **660**, with a metal roof and a historic marker |
| Further south | pink two-storey (645); striped awnings; picket fences at 623 and 642; Italian cypresses at 630 |
| East side, near North St | **624**, a vacant lot behind chain-link with a FOR SALE sign, a cottage at the back, and the developer's mall sign |
| Corners at North St | **801**, cream clapboard on a brick base with red trim and iron-grille doors (NE); a cream two-storey behind an iron fence (NW) |

Labels are street numbers where known. Other parcels have ids: W-xx is west of 8th, E-xx east of 8th, N9-xx faces 9th, BL-x faces Bungalow Ln.

House types are simplified to shotgun, camelback, bungalow, two-storey, apartment, cottage and corner store. The N 9th, Bungalow Ln and cross-street houses weren't covered by the Street View walk, so their styles are still guesses. The street grid's slight skew (about 2.5°) is straightened.

### The rest of Spanish Town

Everything outside the N 8th block is generated from OpenStreetMap by `tools/osm_to_world.py`. That includes N 5th, 6th and 7th, Costello Ln, Lucilla Ln and University Walk, Lakeland Dr, Capitol Ave, State Capitol Dr, and the blocks north of Spanish Town Rd. The tool writes `src/osm_spanishtown.inc`, which is committed, so building the game needs no network access or Python.

| Street | Game centreline |
|---|---|
| N 5th / 6th / 7th | x = −352.6 / −256.4 / −144.7 |
| Costello Ln → Lucilla Ln (north–south part) | x = −94.3 |
| State Capitol Dr / Lakeland Dr | z = −220.7 / −109.3 |
| University Walk and Lucilla Ln (east–west part) | z = 88.8 |

The real grid is a few degrees off square and its streets aren't quite parallel. Rather than rotate the map, the tool rubber-sheets it: each footprint is placed by interpolating between the street centrelines around it, and each of those centrelines lands on a fixed game coordinate. Every street comes out exactly north–south or east–west, and the generated blocks meet the hand-tuned N 8th block without a seam. Straightening drops 6th St's real 15 m jog at Spanish Town Rd.

From the extract the game gets:

- **Streets:** curbs, grass strips and sidewalks, built by cutting the map into cells at every street edge, so the same code also lays out the N 8th block.
- **Houses:** about 230 houses from their footprints and the street their address is on. Each goes through the same shotgun, camelback, bungalow, two-storey, cottage and apartment builders as N 8th, chosen by footprint size, shape and levels. Colours and trim are random from a separate seed, so the hand-tuned block never changes.
- **Other buildings:** rear outbuildings and garages, and flat-roofed civic blocks with window bands and name plaques (Galvez Building, Capitol Park Museum…).
- **Open spaces:** parks and lawns with live oaks (Seventh Street Park), surface parking with cars.
- **Street dressing:** street trees, parked cars on the north–south streets, and red street-name blades at the crossings.

Only N 8th and N 7th have Street View detail; house styles and colours elsewhere are guesses from the footprints.

Street lights are a list the world builds (`World::lamps()`). `World::buildStreetLamps()` runs last and adds a galvanised pole to any street that has a grass strip wide enough for one. It puts each light at least 36 m from any other, away from corners, buildings and anything already standing in the strip. Each frame the renderer copies the 12 lamps nearest the camera, within 70 m, into a uniform buffer for the fragment shader. Each lamp's light fades to zero at 40 m.

### N 7th St

The N 7th block (Spanish Town Rd to North St, one-way northbound) is matched to a 26-frame Street View walk. The walk heads north looking west, then turns at Spanish Town Rd and heads south looking east. The camera positions were mapped into game coordinates through the same rubber sheet. Each house the walk covers gets a row in the `kStreetView` table at the top of `src/neighborhood.cpp`. The row is keyed by a point inside its OpenStreetMap footprint and sets the house's style, wall and roof colours, porch flags, facing, address label and front-yard extras. Houses the walk doesn't cover still use the generic rules.

- **West side:** the ivy-covered wall in front of 658, the white LEGISCON / Police Jury building at 703–707, picket fences and flamingos at 673, and the brick knee wall at 655. Seventh Street Park has a picnic pavilion, an iron fence on brick pillars, a hedge and crape myrtles. The Catholic Presbyterian Apartments tower stands at North St with its red lawn sign.
- **East side:** the blue cottage and coral two-storey (724) behind a wooden fence, iron-fenced bungalows from 716 down, the brick and navy cottages with concrete pads at 656–658, and the slate bungalow at 701 behind a grey wall with white pillars. A small parking lot has a ONE WAY sign.
- **Street:** wooden utility poles along the west grass strip, four of them with cobra-head street lights, no street trees on that side, the historic marker at the Spanish Town Rd corner, the corner bar across the street, and the yellow 659 cottage.

`--spawn -146.7 145 -90` stands in the middle of N 7th looking west at the brick wall and the park gate. Use `90` to look east.

To regenerate the data:

```bash
curl -o spanishtown.osm "https://api.openstreetmap.org/api/0.6/map?bbox=-91.1920,30.4490,-91.1770,30.4585"
```

```bash
python3 tools/osm_to_world.py spanishtown.osm src/osm_spanishtown.inc
```

(The tool needs `shapely` 2.1 or later: `pip install shapely`.)

The same run also writes `src/osm_capitol.inc` next to the output file. The download already includes the Capitol grounds and Capitol Lake, because the API returns whole ways that cross the box. The main `osm_spanishtown.inc` doesn't change.

### N 5th St

N 5th (Spanish Town Rd to State Capitol Dr, one-way southbound) is matched to a 23-frame Street View walk. The `kWalkOverrides` table in `src/neighborhood.cpp` works like `kStreetView`. Its `Custom` rows mark footprints that are built by hand (`buildFifthStreet()`, and `buildSpanishTownRdMid()` for Spanish Town Rd). The generic builds of those lots still run inside `discardBuild()`, so their random draws are used up and nothing else in the neighbourhood changes.

- **East side, south to north:** the blue house at the Spanish Town Rd corner and the white 800 with its brick knee wall and iron fence, both with banana plants. Next is **Capitol View**, two cream flat-roofed wings around a brick-paved courtyard, with green gables over the doors, the sign with its balloons, a FOR RENT sign and banana clumps at both street ends. Then the khaki Craftsman **898** with its two-car garage, crape myrtle and iron fence on the Lakeland corner. North of Lakeland is the two-level **state parking deck**: the lower level is open behind a knee wall, wooden stairs with yellow nosings climb from the fenced lawn to the top deck, and there is chain-link along the top's north side.
- **Street:** head-in parking along the east curb (the numbered state spaces north of Lakeland start at 563) and wooden utility poles on the east strip. There is a stop and ONE WAY sign at Lakeland, DO NOT ENTER at Spanish Town Rd, and speed limit 30 signs.
- **West side:** the Capitol lawn, with park lamps, big live oaks in mulch rings and shrubs, plus the lot drive behind them with cars nosed in.

`--spawn -346.5 -54 90` looks up the Capitol View courtyard. `--spawn -344.2 -180 0` stands at the foot of the deck stairs.

### Spanish Town Rd, N 3rd to N 5th

West of N 5th, Spanish Town Rd runs past the foot of the Capitol grounds (`src/west_end.cpp`). It replaces the old Capitol ribbon road there.

- **North side:** magnolias and conifers, and lamp posts wrapped in wreaths with red bows. The central walk runs up to the Capitol between mulch beds of yuccas, with benches and bins.
- **South side:** the museum lot between N 3rd and N 4th, with its barrier arm, and the glass pavilion behind it. Three state office towers stand on N 4th. Crape myrtle rows and a live oak line the museum walk.
- **Street:** cars parked on both curbs, red NO PARKING curbs, and stop signs at N 3rd and N 4th.

### Spanish Town Rd, N 5th to N 7th

This stretch is matched to a 22-frame Street View walk east along the road and back. It crosses N 6th. The houses are rows in `kWalkOverrides`.

- **North side, west to east:** the marigold cottage at 507 with a flamingo behind its picket fence, the sage shotgun at 523, and the grey bungalow at 543 among its trees. Then come the **555** townhouses: orange brick below, a dark mansard with white dormers above, a white garage door and azaleas. Past N 6th are the white stucco twins at 601 and 605 with arched windows. **615** has a brick ground floor, white siding with red shutters above, and a gravel lot out front. Then the open lawn with its big oaks, and the white stucco 657 with its red tile roof and planters.
- **South side, west to east:** the white office raised over its carport (the cat can get under it), with an SSG sign on the lawn. Then the green-trim Craftsman at 526 with its OFFICER ON PATROL sign, the charcoal shotgun at 536, and the weathered grey 604 with a roll-off dumpster of old shingles on the lawn. The dumpster is hollow, so the cat can jump in. Next are the sage cottage at 612 with its low wooden fence and bins, the blue-grey 616 with bananas, the tan Craftsman at 618, the white cottage at 640, and the brown 650 with bananas.
- **Street:** wooden utility poles and wires along the north strip, a SPEED LIMIT 25 and NO PARKING ANY TIME pole in front of 501, and a pedestrian-crossing sign at N 7th.

`--spawn -278 3 180` looks at the 555 townhouses. `--spawn -243 -3 0` looks at 604 and the dumpster.

### Spanish Town Rd, N 7th to N 9th

The last stretch is matched to a 29-frame walk from the corner bar at N 7th to the I-110 overpass at N 9th, and back.

- **740** is the slate-blue story-and-a-half with a full-width **screened porch** under its front gable. It has a white kick rail, black screens, a screen door in the middle and a little balcony window up in the gable. The screen door's lower panel is torn out, so the cat can climb the steps and slip inside. The porch has wicker chairs, a fern and a ceiling fan.
- **North side, west to east:** the white two-storey at 715, then 725 with a vine grown over its porch (the cat can hide in it). Past Costello Ln are the grey two-storey with a sago palm and the lavender cottage at 737. Next is **749**, salmon stucco with two storeys of arched loggias, teal rails, a flamingo upstairs and a banana, with a gravel lot, an SUV and a dumpster beside it. Then the tan apartments at 759 with a pickup behind an iron fence, 763, the olive Craftsman at 769, and the brown two-storey at 779 on the N 8th corner. Past N 8th are the yellow stucco 805 and 817, whose black picket fence is hung with Mardi Gras beads. Then 821 with its metal awnings and **825**, pink stucco over a double garage. Last is 801 on the N 9th corner, with a white pergola, bananas, a tall palm and a graffitied utility cabinet.
- **South side:** the pink cottage at 714 and the white 718, then the cream 730, 740, and the grey 746 before Bungalow Ln. The colours of the hand-built N 8th block's corner houses were matched to the photos too.
- **Street:** wooden poles and wires down the south strip, an OFFICER ON PATROL sign, a ONE WAY sign on N 8th's north corner, and a traffic signal at N 9th.

`--spawn -86 2 0` faces 740's porch. `--spawn -67 2 180` faces 749.

### Capitol Grocery

The barn-red two-storey on the NE corner of N 7th and Spanish Town Rd is the **Capitol Grocery** (`src/grocery.cpp`).

- **Outside:** a recessed upstairs balcony with a window AC unit, wooden stairs up the east side, and a green awning over a run of big white-framed display windows and transoms. The cat can nap on the awning.
- **Entrance and patio:** the glass door faces Spanish Town Rd and has a neon OPEN sign beside it. A fenced paver patio in front has bistro tables and chairs, a teal umbrella, pumpkins and a hay bale.
- **Sign:** a big round green "CAPITOL GROCERY" sign stands on a post at the patio corner. It reads from both sides: from Spanish Town Rd and from up N 7th.
- **Interior (seen through the glass):** a deli counter with a menu board on the right, cafe tables and an upright piano on the left, three short grocery aisles toward the back, and a lit wall of drink and dairy coolers across the back. The glass is a separate alpha-blended layer (`World::glassVerts`) drawn with the transparent pass. The shop is closed to the cat; she can only look in.

`--spawn -132 3 180` faces the shop front. `--spawn -131 -12 180` drops the cat inside for a look around.

**Banana plants** (`buildBanana`) grow wherever the photos showed them: at the 501 corner house, at 504, at Capitol View, at 616, 650, 749 and 801, and in about one front yard in seven elsewhere in the neighbourhood. Sago palms and a tall fan palm come from `buildPalm`.

`--spawn -490 -9 180` looks up the walk to the Capitol.

### State Capitol and Capitol Lake

The grounds north-west of Spanish Town come from the same extract, through the same rubber sheet, so the Capitol lines up with State Capitol Dr and N 5th. The tool writes them to `src/osm_capitol.inc`, and `src/capitol.cpp` builds them with their own random seed, so nothing in Spanish Town changes.

- **The Capitol** sits on its OpenStreetMap footprint. It has a limestone base, wings and central block, a portico with four piers and bronze doors, and the 48 front steps (one per state in 1932) between stepped cheek walls with sculpture plinths. The tower rises in set-back stages to the octagonal lantern and cupola, about 137 m up. The steps are climbable; the building itself is solid.
- **Grounds:** State Capitol Dr's loops in front of the Capitol, Capitol Access Rd, Capitol Lake Dr and the footpaths, with tree rows, park oaks, parking lots with cars, and lamp posts along the roads and paths. Huey P. Long's grave and statue stand in the garden south of the Capitol, and other memorials have plaques. Also on the grounds: the Old Arsenal powder magazine (museum sign, walled yard), the Pentagon Barracks and the Capitol Annex.
- **Capitol Lake:** the water is triangulated from the lake polygons and has animated ripples. The shore has a riprap edge. The south shore is walkable from N 5th to the Capitol Lake Dr causeway. Water colliders keep the cat out of the lake; she can't get more than about 1.5 m past the waterline.

The playable area stops at a wall south of the museum lot (z = 52) west of N 5th, at x = −612 (west of the Annex) and at z = −472 (north of the lake's south shore). The east wall runs along I-110.

## Story context (not implemented)

A stray kitten with a death-before-domestication attitude. Her mother was taken in by a neighbourhood cat lover. Getting "adopted" will trigger an escape minigame, and collars of different grades will deter human capture attempts. The tone is dark but light-hearted: violent but not gory, with flamingos, Mardi Gras beads in the oaks, historic shotgun houses and porch culture. A developer, "Pelican State Development LLC", wants to turn the block into The Shoppes at Spanish Town.
