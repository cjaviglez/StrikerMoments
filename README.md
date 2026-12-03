# Striker Moments — 2D Soccer Match-Actions Game (C++17 + raylib)

**Striker Moments** is a colorful 2D soccer highlights videogame programmed in **C++17** using **raylib**. Starting from an interactive menu, players step into decisive moments of a 90-minute soccer match—**Penalties, Free Kicks, Corners, 1v1 Breakaways, and Cross Volleys**—with real-time **aiming, potency (power), curve/spin, and dynamic margin-of-error** mechanics against a **physics-based, adaptive goalkeeper AI**.

![Striker Moments Main Menu](resources/screenshots/01_main_menu.png)

---

## Quick Download & Play (Windows 10 / 11)

No compiler or external DLLs are required to play the prebuilt Windows executable!

1. **Download the full game folder (ZIP)**:
   - [**Download StrikerMoments (ZIP — Recommended)**](https://github.com/cjaviglez/StrikerMoments/archive/refs/heads/main.zip) *(or click the green **`Code` → `Download ZIP`** button at the top of this page)*
   - Or download just the standalone executable directly: [**Download `StrikerMoments.exe`**](https://github.com/cjaviglez/StrikerMoments/raw/main/StrikerMoments.exe) *(note: unzipping the full folder keeps `resources/ui_font.ttf` alongside the `.exe` for crisp TrueType fonts!)*
2. **Extract (Unzip)** the downloaded folder anywhere on your computer (keep `StrikerMoments.exe` together with the `resources/` folder so the custom TrueType font loads crisply!).
3. Double-click **`StrikerMoments.exe`** to launch the game!

> **Note:** On first launch, Windows SmartScreen may ask to confirm running an unsigned student executable—click **More info → Run anyway**.

---

## Gameplay Showcase

| Penalty Kick (Aim + Potency + Margin of Error) | Free Kick (Jumping Wall + Curve Preview) |
| :---: | :---: |
| ![Penalty Kick](resources/screenshots/02_penalty_aim_power.png) | ![Free Kick](resources/screenshots/03_free_kick_wall_curve.png) |

| Corner Kick (Delivery Zones + Timed Header) | 1v1 Breakaway (Rushing Goalkeeper) |
| :---: | :---: |
| ![Corner Kick](resources/screenshots/04_corner_zones.png) | ![1v1 Breakaway](resources/screenshots/05_breakaway_rushing_gk.png) |

| Cross Volley (Moving Cross + Timing Sweet Spot) | Settings (Volume Slider, Fullscreen/Windowed, AI & Kits) |
| :---: | :---: |
| ![Cross Volley](resources/screenshots/06_cross_volley.png) | ![Settings Page](resources/screenshots/07_settings_page.png) |

---

## How to Play & Controls

### Controls
| Action | Mouse / Keyboard |
| :--- | :--- |
| **Aim Target** | Move **Mouse** (or **Arrow Keys** / **WASD**) |
| **Charge Potency & Shoot** | **Hold Left Click** (or **`Space`**) to charge power, **release** to strike |
| **Corner / Volley Timing Strike** | **Single Left Click** (or **`Space`**) when the marker enters the green/gold sweet spot |
| **Curve / Spin (Free Kicks)** | **`Q`** (bend left) / **`E`** (bend right) or **Mouse Scroll Wheel** |
| **Toggle Fullscreen / Windowed** | **`F11`** (or via the **Settings** page) |
| **Skip Highlight Poster / Result Banner** | **Left Click** or **`Space`** |
| **Reset Current Rep (Practice Mode)** | **`R`** |
| **Return to Main Menu** | **`ESC`** |

### Game Modes
- **START MATCH (90-Minute Highlight Reel)**: Play an 8-moment match (`11'` through `90+2'`) featuring all 5 soccer actions in randomized order against an AI club (`FC Nova`, `Atletico Pulse`, `Real Aurora`, etc.). Between highlights, a readable highlight poster introduces the next situation and any opponent counter-attack goals. Earn bonus points for **Top Bins** corners, curled free kicks, cheeky chips, and goal streaks!
- **PRACTICE ACTIONS**: Jump straight into any of the 5 soccer actions to practice endlessly (`R` to reset immediately).
- **SETTINGS**: Adjust **Master Volume (`0%–100%`)** with an interactive slider, `-`/`+` buttons, **Mute**, and **Test Sound**; switch seamlessly between **Windowed (`1280×720`)** and **Fullscreen** (`F11` anytime) with crisp 16:9 aspect-ratio scaling; pick from **3 Goalkeeper AI difficulties** (`Amateur`, `Pro`, `World Class`) and **5 colorful jersey palettes** (`Samba Gold`, `Sky Albiceleste`, `Fury Crimson`, `Neon Striker`, `Royal Sunset`). Settings save automatically to `striker_settings.cfg`.
- **HIGH SCORES & PLAYER NAMES**: Type your name right on the **Main Menu** or on the **Match Summary** screen after full time and click **SAVE SCORE**—every score is saved under the entered player's name (along with match scoreline, shot accuracy %, and difficulty) in `striker_scores.csv`, and your chosen name is also displayed live on the match scoreboard!

---

## Game Mechanics Explained

### 1. Aim, Potency & Dynamic Margin of Error
Every shot balances **placement**, **speed**, and **accuracy**:
- **Aim Reticle**: Pick any target `(x, y)` across the goal face. Subtle golden corner arcs mark the **Top Bins** bonus zones.
- **Potency (Power Bar)**: Low power produces a slow, surgical shot; high power launches a fast rocket (`14.5 m/s` up to `34.0 m/s`) that gives the goalkeeper far less time to dive.
- **Margin-of-Error Ring**: Drawn live around your crosshair, shifting color from **mint green → warm amber → coral red** as dispersion grows:
  $$\text{errorRadius} = \text{baseError} + (0.02 + 0.205 \cdot \text{power}^{1.95}) + 0.06 \cdot |\text{curve}| + 0.28 \cdot \text{timingError}$$
  When you kick, the true landing spot is sampled with a **clamped 2D Gaussian (`std::normal_distribution`)** so shots realistically cluster near your bullseye while overpowering near `95–100%` risks rattling the crossbar or flying wide.

### 2. Five Distinct Soccer Match Actions
1. **Penalty Kick (`PenaltyScenario`)**: 11m spot duel with tight base accuracy and goalkeeper mind-games.
2. **Free Kick (`FreeKickScenario`)**: 20m–26m set piece with a jumping 4-player defensive wall and live dotted **Magnus curve preview**.
3. **Corner Kick (`CornerScenario`)**: Two-phase action—choose your cross delivery zone (`Near Post`, `Penalty Spot`, `Far Post`), then hit the green/gold **Timing Sweet Spot** as the cross arcs in to power a header on goal.
4. **1v1 Breakaway (`BreakawayScenario`)**: The goalkeeper rushes out toward you in real time, shrinking your shooting angle. Shoot early, place it low, or aim high with light potency (`<= 58%`) to **chip** right over the keeper!
5. **Cross Volley (`VolleyScenario`)**: Track a moving lateral cross and click right as it enters the glowing **Strike Zone** for a thunderbolt volley.

### 3. Intelligent, Realistic Goalkeeper AI (`GoalkeeperAI`)
Rather than saving everything or flipping a blind coin, the goalkeeper uses a human-like physics and decision model:
- **Reaction Delay & Dive Physics**: Computes real ball flight time (`distance / speed`), subtracts human reaction delay (`0.20s–0.34s` depending on difficulty, plus curve-reading confusion and subtle Gaussian variance), and calculates physical reach (`diveSpeed * availableTime + armSpan`).
- **Three Realistic Outcomes**:
  - Within core reach → **Clean Save**.
  - Edge of fingertips → **Fingertip Parry**, **Tipped onto the Post**, or **Deflected Goal** (too hot to handle!).
  - Outside reach → **Unstoppable Goal** (well-placed high-power corner shots genuinely beat the keeper!).
- **Adaptive Pattern Memory**: Tracks your last 5 shots in a `std::deque<Vec2>`. Repeatedly shooting to the same side subtly shifts the keeper's anticipation bias toward that side—rewarding players who mix up their corners!

---

## C++17 Project Architecture (OOP Design)

The project separates pure C++ simulation logic (`soccer_core`, zero graphics dependency) from the `raylib` 2D rendering, particle, and audio frontend:

```text
StrikerMoments/
├── .vscode/                    # VS Code build, debug & IntelliSense configs
├── cmake/                      # Cross-compilation toolchain (MinGW-w64)
├── resources/                  # Bundled TrueType UI font & showcase screenshots
├── src/
│   ├── main.cpp                # Application entry point
│   ├── core/
│   │   ├── Types.h             # Shared math, team palettes, enums & shot structs
│   │   ├── BallPhysics.h/.cpp  # Margin-of-error, Gaussian sampling & 3D trajectory
│   │   ├── GoalkeeperAI.h/.cpp # Reaction physics, pattern memory & dive evaluation
│   │   ├── MatchManager.h/.cpp # 8-moment match reel, opponent AI & Scenario factory
│   │   └── ScoreManager.h/.cpp # <fstream> CSV leaderboard & career stats persistence
│   ├── scenarios/
│   │   ├── Scenario.h          # Abstract OOP base class (polymorphic interface)
│   │   ├── PenaltyScenario.*   # 11m Penalty Kick
│   │   ├── FreeKickScenario.*  # Jumping Wall + Curve Free Kick
│   │   ├── CornerScenario.*    # 2-Phase Cross & Header Timing
│   │   ├── BreakawayScenario.* # Rushing Keeper 1v1 + Chip
│   │   └── VolleyScenario.*    # Moving Cross First-Time Volley
│   ├── render/
│   │   ├── PitchRenderer.*     # Colorful 2D stadium, rippling net, characters & HUD
│   │   ├── ParticleSystem.*    # Goal confetti, post sparks, turf puffs & save bursts
│   │   └── ProceduralAudio.*   # In-memory synthesized PCM sound effects
│   └── game/
│       └── Game.h/.cpp         # Menu state machine & main 60 FPS game loop
├── tests/
│   └── test_core.cpp           # Automated unit tests (physics, AI calibration, File I/O)
├── CMakeLists.txt              # Cross-platform C++17 build (auto-fetches raylib 5.5)
├── Makefile                    # Quick make / make test / make run targets
├── build.bat                   # One-click Windows build script
├── StrikerMoments.code-workspace
└── StrikerMoments.exe          # Prebuilt standalone 64-bit Windows executable
```

### Key C++ Concepts Demonstrated
- **Inheritance & Polymorphism**: Abstract base class `Scenario` extended by 5 concrete scenario classes managed via `std::unique_ptr<Scenario>`.
- **Encapsulation & Decoupled Architecture**: Pure simulation static library (`soccer_core`) tested independently of graphics via `ctest`.
- **STL & Modern C++17**: `std::unique_ptr`, `std::vector`, `std::deque`, `std::array`, `<random>` (`std::mt19937`, `std::normal_distribution`), and `<fstream>` CSV persistence.

---

## Building from Source (Windows, macOS, Linux)

Requires **CMake 3.16+**, **Git**, and a **C++17 compiler** (`MSVC`, `MinGW-w64`, `Clang`, or `GCC`). CMake automatically downloads and compiles **raylib 5.5** on first configure.

### Windows (One-Click Script)
Double-click **`build.bat`** or run it from Command Prompt:
```bat
build.bat
```

### Cross-Platform CMake (Windows / macOS / Linux)
```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
```

### Using Make (Linux / macOS / MSYS2)
```bash
make          # Configure & build
make test     # Run automated simulation & AI unit tests
make run      # Launch the game
```

### Running Automated Unit Tests
```bash
ctest --test-dir build --output-on-failure -V
```
Tests verify margin-of-error monotonicity, Gaussian dispersion bounds, Monte Carlo goalkeeper realism & habit adaptation, defensive wall collisions, polymorphic scenario progression, and CSV file I/O round-trips.
