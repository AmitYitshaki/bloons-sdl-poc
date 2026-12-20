# Bloons TD Mock-up (`bloons-sdl-poc`)

A standalone **C++20 / SDL3** mock-up inspired by *Bloons TD*, created for a third-year Computer Science course project at the Academic College of Tel Aviv-Yaffo.

Its purpose is to demonstrate the planned **visual design, layout, animations, and gameplay flow** to the course instructor. It is intentionally separate from the actual ECS-based course implementation maintained in [`AmitYitshaki/bloons-td`](https://github.com/AmitYitshaki/bloons-td).

## Current Behavior

The current mock-up is a **scripted, non-interactive gameplay demonstration** (about 160 seconds at 60 FPS, initially `1280×720` with a `1920×1080` logical canvas). It uses the updated art from the ECS project and plays automatically.

A keyboard overlay in the lower-left corner highlights the arrow key corresponding to the player's current movement and the space bar when the player jumps. All keys return to their normal appearance when the player stops and lands.

- **Map selection.** The cursor previews Meadow, Desert, and Space, selects Meadow, and presses Play.
- **Round 1.** The player places a Dart Monkey and a Bomb Cannon, moves around the map, and fires darts alongside the towers.
- **Upgrade.** The player buys Golden Boots for faster movement and path jumps, then a hat with goggles to detect Camo bloons and increase attack range.
- **Round 2.** The player buys a Monkey Boat, demonstrates water-only placement, and fights a stronger wave. Towers ignore Camo bloons, and Iron bloons can only be damaged by bombs. The player moves to positions near concentrated groups of bloons.
- **Round 3.** The player equips a Royal Suit for stronger, faster darts and buys two fast towers. A lone, slow Zeppelin enters the map. The player follows it, jumping across the path when needed to stay in attack range, and successfully defeats it.
- **Round 4.** The player spends the remaining budget on fast boats and another tower. A second Zeppelin advances alongside a large swarm of bloons and releases more bloons when it bursts, eventually overwhelming the defenses.
- **Ending.** The lives counter reaches zero and the `DEFEAT` screen stays visible. Press **R** to replay or **Esc** to quit at any time.

## Prerequisites

- **Git**
- **CMake 4.2+** (required by `CMakeLists.txt`)
- **C++20 compiler** (e.g., MinGW GCC, MSVC, or Clang)
- **Ninja** (optional; used by default in CLion on Windows)

All runtime assets are included in the repository. Python is not required to build or run the mock-up.

## Setup

The third-party SDL libraries are excluded via `.gitignore` (`lib/`), so clone them into `lib/` after cloning this repository.

```bash
git clone https://github.com/AmitYitshaki/bloons-sdl-poc.git
cd bloons-sdl-poc

# Clone SDL3 and SDL3_image into lib/
mkdir -p lib
git clone https://github.com/libsdl-org/SDL.git lib/SDL
git clone https://github.com/libsdl-org/SDL_image.git lib/SDL_image
```

*(Windows PowerShell: replace `mkdir -p lib` with `New-Item -ItemType Directory -Force lib`.)*

### Tested Dependency Commits (Optional)

If you want the exact revisions this mock-up was built and tested against:

```bash
git -C lib/SDL checkout f0ba99fe51d116c88a200d0a5764fda5c6849e19
git -C lib/SDL_image checkout 2e55e0fa25ca5cac5697cd061aa89a86071ce53e
```

## Build and Run

### Option 1 — Command Line (CMake)

```bash
# Configure
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug

# Build (SDL3 and SDL3_image are compiled statically; the first build takes a moment)
cmake --build build --config Debug --target bloons_sdl_poc
```

Run from the repository root (or from the folder containing the executable, since `CMakeLists.txt` copies `assets/` next to it post-build):

- **Windows:** `.\build\bloons_sdl_poc.exe`
- **Windows with a multi-configuration generator (e.g., Visual Studio):** `.\build\Debug\bloons_sdl_poc.exe`
- **Linux / macOS:** `./build/bloons_sdl_poc`

### Option 2 — CLion

1. Open the cloned `bloons-sdl-poc` directory in CLion.
2. Wait for CMake to finish configuring (CLion bundles CMake, Ninja, and MinGW on Windows).
3. Select the `bloons_sdl_poc` run configuration and click **Run** (or **Debug**).

### Option 3 — VS Code

1. Install the **C/C++** (`ms-vscode.cpptools`) and **CMake Tools** (`ms-vscode.cmake-tools`) extensions.
2. Open the repository folder in VS Code and select a C++20 kit/compiler when prompted.
3. Configure and build the `bloons_sdl_poc` target via CMake Tools (or your own local `.vscode/tasks.json` / `.vscode/launch.json`).
4. When debugging, set `"cwd": "${workspaceFolder}"` so the relative `"assets/..."` paths resolve properly.

*(If you only have CLion's bundled toolchain on Windows and not standalone CMake/MinGW on `PATH`, point CMake Tools and `launch.json` at `<CLion>\bin\cmake\win\x64\bin\cmake.exe`, `<CLion>\bin\ninja\win\x64\ninja.exe`, `<CLion>\bin\mingw\bin\gcc.exe` / `g++.exe`, and `<CLion>\bin\gdb\win\x64\bin\gdb.exe`.)*

## Jumping to a Specific Frame (Debug)

You can start playback at any frame by defining `BLOONS_DEBUG_START_FRAME`:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS="-DBLOONS_DEBUG_START_FRAME=2308"
cmake --build build --config Debug --target bloons_sdl_poc
```

Frame `2308` jumps directly to the start of Round 2 combat. Frame `5471` starts the solo Zeppelin battle, while frame `7324` starts the final round. To return to the beginning, reconfigure with `-DCMAKE_CXX_FLAGS=""`.

To export individual frames without opening the game window, run the following command from the repository root.

```powershell
.\build\bloons_sdl_poc.exe --dump tools/screens 155 1000 1860 2000 2670 5140 6000 6713 6859 7324 8000 9129 9520
```

The command saves PNG screenshots and prints the current phase, money, lives, bloon count, pop count, and whether the Zeppelin has burst. On Linux or macOS, use `./build/bloons_sdl_poc` in place of the Windows executable path.

## Project Structure

```text
bloons-sdl-poc/
├── CMakeLists.txt      # CMake build config (static SDL3 + SDL3_image, copies assets/)
├── main.cpp            # Entire scripted mock-up (single translation unit)
├── assets/             # Maps, character/tower sprites, UI, and fonts from the ECS project
├── ASSET_PROMPTS.md    # Historical art prompts for the original mock-up
└── tools/              # Legacy asset-processing tools and local screenshot output
```

## Troubleshooting

- **Missing `lib/SDL` or `lib/SDL_image` error during configure:** Make sure you cloned both repositories into `lib/SDL` and `lib/SDL_image` (see [Setup](#setup)).
- **CMake version too old:** `CMakeLists.txt` specifies `cmake_minimum_required(VERSION 4.2)`. Update CMake or use CLion's bundled CMake.
- **`Failed to load assets/...` at startup:** Run the binary from either the project root or the executable's directory (where `assets/` is copied during build).
- **Stale assets in the build directory:** CMake uses `copy_directory_if_different`, which does not remove deleted files from the output directory. Run from the repository root to use the current assets, or clean and rebuild the target.
