# Snake & Ladder (raylib C Edition)

A smooth, animated desktop **Snake & Ladder** game written in pure C using **raylib**, featuring zero external asset dependencies—all graphics, particle effects, sound effects, and chiptune background music are generated procedurally in code.

---

## Features

* **5 Playable Maps with Unique Weather & Special Tiles:**
  * **Classic:** Balanced board with **Lucky Tiles (`+3`)** and floating dust motes.
  * **Jungle:** Snake-heavy board with **Vine Boost (`+2`)** tiles and glowing fireflies.
  * **Ice Land:** Ladder-rich fast-paced board with **Freeze Tiles (`ICE`)** that skip a turn and falling snowflakes.
  * **Desert:** High-variance long snakes and ladders with **Mirage Tiles (`MRG`, $\pm 3$)** and wind-blown sand streaks.
  * **Sandbox (Custom Board Editor):** Interactive map builder—click any two squares on the board to place custom ladders (bottom $\rightarrow$ top) or snakes (top $\rightarrow$ bottom).
* **2–4 Players (Human & CPU):**
  * Mix and match human players and CPU opponents.
  * Editable player names with validation for blank or duplicate entries.
  * Distinct color-coded tokens with unique shape emblems.
* **Classic Rules & Game Juice:**
  * **Roll-a-6 Bonus & Three-Sixes Penalty:** Rolling a `6` grants a bonus roll; three `6`s in a row resets the player to where their turn started.
  * **Curved Snake Sliding:** Tokens slither along the oscillating sine-wave curve of each snake.
  * **3D-Style Tumbling Dice, Screen Shake, Hit-Stop & Floating Callouts.**
* **Zero-Asset Procedural Audio:**
  * Synthesized in memory via `LoadSoundFromWave()`—includes wooden dice clacks, step hops, ladder chimes, snake slides, victory fanfare, and an 8-bar chiptune background music loop (`BGM`).
* **Quality of Life & UI:**
  * **Hall of Fame (`winners.txt`):** Persistent match winner leaderboard viewable from the home screen.
  * **Match Superlatives:** End-of-game highlights (*Most Snakes Bitten*, *Longest Ladder Climbed*, *Most Distance Traveled*).
  * **Error & Exit Screens:** Built-in diagnostics logging (`error_log.txt`) and confirmation dialogs.
  * **1x / 2x Animation Speed Toggle**, **3-Line Turn Log**, and **Mid-Game Pause Menu**.

---

## Controls

| Screen / Mode | Input | Action |
| :--- | :--- | :--- |
| **Main Menu** | `2` / `3` / `4` or Click | Select number of players |
| | Click Name / `HUMAN`/`CPU` | Edit player name or toggle AI opponent |
| | `ENTER` or Click `SELECT MAP >` | Proceed to map selection |
| | `ESC` or Click `EXIT` | Open exit confirmation screen |
| **Map Select** | `LEFT` / `RIGHT` or `1`–`5` | Browse maps |
| | `E` or Click `EDIT SANDBOX` | Open Sandbox board editor (when on Map 5) |
| | `ENTER` / `SPACE` | Start match |
| | `BACKSPACE` | Return to main menu |
| **Sandbox Editor** | Left Click (2 squares) | Low $\rightarrow$ High = Ladder, High $\rightarrow$ Low = Snake |
| | Left Click (existing head/base) | Remove existing snake or ladder |
| | `ENTER` / `ESC` | Save and return to map selection |
| **Gameplay** | `SPACE` or Click `ROLL` | Roll the dice |
| | `TAB` | Toggle `1x` / `2x` animation speed |
| | `M` | Mute / unmute sound effects (`SFX`) |
| | `B` | Toggle chiptune background music (`BGM`) |
| | `ESC` or `P` | Open pause menu |
| | `F11` | Toggle fullscreen |

---

## Build & Run

### Prerequisites
* A C compiler (**GCC / MinGW-w64** on Windows, **GCC / Clang** on Linux/macOS)
* [**raylib**](https://www.raylib.com/) (v5.0 or newer)

### Windows (MinGW / w64devkit)
```bash
gcc hello.c -o snake.exe -lraylib -lopengl32 -lgdi32 -lwinmm
snake.exe

