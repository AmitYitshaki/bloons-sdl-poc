# Bloons TD Mock-up (`bloons-sdl-poc`)

A standalone **C++20 / SDL3** mock-up inspired by *Bloons TD*, created for a third-year Computer Science course project at the Academic College of Tel Aviv-Yaffo.

Its purpose is to demonstrate the planned **visual design, layout, animations, and gameplay flow** to the course instructor. It is intentionally separate from the actual ECS-based course implementation maintained in [`AmitYitshaki/bloons-td`](https://github.com/AmitYitshaki/bloons-td).

## Current Behavior

The current mock-up is a **scripted, non-interactive ~29-second scene** (~60 FPS, `1280×720`) driven purely by the frame counter in `main.cpp`:

- **Round 1**: Places a Dart Monkey and a Bomb Cannon, presses Start, pops 2 red, 2 blue, and 2 yellow bloons (yellow splits into 2 blues), and awards a `+$100` round bonus.
- **Round 2**: Places a second Dart Monkey, presses Start, and clears 4 black bloons (each splits into 4 yellows → 8 blues → 8 reds).
- **Ending**: Displays the `VICTORY!` banner and holds on the final frame until the window is closed (`SDL_EVENT_QUIT`).

## Prerequisites

- **Git**
- **CMake 4.2+** (required by `CMakeLists.txt`)
- **C++20 compiler** (e.g., MinGW GCC, MSVC, or Clang)
- **Ninja** (optional; used by default in CLion on Windows)

> Python 3 with `Pillow`, `numpy`, and `scipy` is only needed if you want to re-run the optional asset/path scripts under `tools/`. It is **not** required to build or run the mock-up.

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
cmake --build build --target bloons_sdl_poc
```

Run from the repository root (or from the folder containing the executable, since `CMakeLists.txt` copies `res/` next to it post-build):

- **Windows:** `.\build\bloons_sdl_poc.exe`
- **Linux / macOS:** `./build/bloons_sdl_poc`

### Option 2 — CLion

1. Open the cloned `bloons-sdl-poc` directory in CLion.
2. Wait for CMake to finish configuring (CLion bundles CMake, Ninja, and MinGW on Windows).
3. Select the `bloons_sdl_poc` run configuration and click **Run** (or **Debug**).

### Option 3 — VS Code

1. Install the **C/C++** (`ms-vscode.cpptools`) and **CMake Tools** (`ms-vscode.cmake-tools`) extensions.
2. Open the repository folder in VS Code and select a C++20 kit/compiler when prompted.
3. Configure and build the `bloons_sdl_poc` target via CMake Tools (or your own local `.vscode/tasks.json` / `.vscode/launch.json`).
4. When debugging, set `"cwd": "${workspaceFolder}"` so the relative `"res/..."` asset paths resolve properly.

*(If you only have CLion's bundled toolchain on Windows and not standalone CMake/MinGW on `PATH`, point CMake Tools and `launch.json` at `<CLion>\bin\cmake\win\x64\bin\cmake.exe`, `<CLion>\bin\ninja\win\x64\ninja.exe`, `<CLion>\bin\mingw\bin\gcc.exe` / `g++.exe`, and `<CLion>\bin\gdb\win\x64\bin\gdb.exe`.)*

## Jumping to a Specific Frame (Debug)

You can start playback at any frame by defining `BLOONS_DEBUG_START_FRAME`:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS="-DBLOONS_DEBUG_START_FRAME=1100"
cmake --build build --target bloons_sdl_poc
```

Frame `1100` jumps directly to the start of Round 2.

## Project Structure

```text
bloons-sdl-poc/
├── CMakeLists.txt      # CMake build config (static SDL3 + SDL3_image, copies res/)
├── main.cpp            # Entire scripted mock-up (single translation unit)
├── res/                # Runtime PNG assets and sprite sheets (loaded from "res/...")
├── assets_raw/         # Source art inputs for tools/prepare_assets.py
├── ASSET_PROMPTS.md    # Image-generation prompts and checklists used for art assets
└── tools/              # Asset processing, path tracing, and offscreen screenshot helpers
    ├── prepare_assets.py
    ├── trace_path.py
    ├── path_points.txt
    └── harness/        # Standalone offscreen frame renderer (Linux-oriented CMake paths)
```

## Troubleshooting

- **Missing `lib/SDL` or `lib/SDL_image` error during configure:** Make sure you cloned both repositories into `lib/SDL` and `lib/SDL_image` (see [Setup](#setup)).
- **CMake version too old:** `CMakeLists.txt` specifies `cmake_minimum_required(VERSION 4.2)`. Update CMake or use CLion's bundled CMake.
- **`Failed to load res/...` at startup:** Run the binary from either the project root or the executable's directory (where `res/` is copied during build).
- **Stale file in `build/res/` after deleting an asset:** CMake uses `copy_directory_if_different`, which does not remove deleted files from the output directory. Delete `<build-dir>/res` and rebuild if needed.
