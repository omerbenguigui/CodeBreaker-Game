# Code Breaker 2.2

[Portfolio](https://omerbenguigui.github.io/portfolio/#codebreaker) · [עברית](https://omerbenguigui.github.io/portfolio/he.html#codebreaker) · [Full video · 4:00](https://omerbenguigui.github.io/portfolio/codebreaker.html) · [Direct MP4](https://raw.githubusercontent.com/omerbenguigui/CodeBreaker-Game/main/docs/walkthrough.mp4) · [LinkedIn](https://www.linkedin.com/in/omer-benguigui-04296835a/)

**C11 · WebAssembly · MSVC · GCC · GitHub Actions** &nbsp; [![Build and tests](https://github.com/omerbenguigui/CodeBreaker-Game/actions/workflows/test.yml/badge.svg)](https://github.com/omerbenguigui/CodeBreaker-Game/actions/workflows/test.yml)

**[Play now](https://omerbenguigui.github.io/portfolio/play/index.html)** · [עברית](https://omerbenguigui.github.io/portfolio/play/index.html?lang=he) · [Browser setup and cross-device saves](web/)

**On mobile and desktop**, play as a guest or sign in to share solo saves between Windows and the WebAssembly edition. Review match history, personal bests, achievements and Challenge win streaks. The browser offers English and Hebrew, light and dark themes and optional sound effects.

## About

Code Breaker is a Bulls and Cows game written in C11. Crack a code in ten guesses, play a friend on the same keyboard or challenge the computer to solve your secret. Play offline or use a Supabase account to resume solo rounds on another computer or phone.

**[Play on Windows x64](https://github.com/omerbenguigui/CodeBreaker-Game/releases/download/v2.2.0/CodeBreaker-2.2.0-win64.exe)** · **[Visual Studio source ZIP](https://github.com/omerbenguigui/CodeBreaker-Game/archive/refs/heads/main.zip)** · [Release notes](docs/release-notes-2.2.0.md) · [Solver design](docs/architecture.md) · [Changelog](CHANGELOG.md)

## Gameplay

[![Full Code Breaker tour · 4:00](https://raw.githubusercontent.com/omerbenguigui/omerbenguigui/main/previews/CodeBreaker-Game.png?v=full240)](https://omerbenguigui.github.io/portfolio/codebreaker.html)

**[Watch with sound · 4:00](https://omerbenguigui.github.io/portfolio/codebreaker.html)** · [MP4 file](docs/walkthrough.mp4) · [Still preview](docs/walkthrough.png) · [Hebrew subtitles](docs/walkthrough.he.srt)

| Time | Walkthrough |
| --- | --- |
| 0:00 | Resume Nova’s Expert challenge in the console |
| 0:59 | Narrow 5,040 possible codes to one |
| 1:42 | Play a two-player round in the WebAssembly edition |
| 2:30 | Resume a native C save in the desktop browser |
| 3:06 | Continue an Expert challenge in a separate mobile browser session |
| 3:36 | Check history, achievements, language and sound |

The tour combines recorded console output and browser captures with edited timing, English explanations, Hebrew subtitles and original music. The account test uses the project’s SQL on a temporary local database and a simulated phone viewport. The native client reads the updated result and hint back from that database.

## Play your first round

1. Run the unsigned Windows executable from a writable folder or [build the game in Visual Studio](#visual-studio-2022).
2. Press Enter. Choose **3 Local Player** and enter a name, or choose **2 Create Account** to enable cloud saves.
3. Select **1 Classic**, then **1 Easy**. Try `012` and use the feedback to choose your next guess.

[Welcome](docs/welcome.svg) · [Main menu](docs/menu.svg) · [Expert round](docs/demo.svg) · [Solved example](docs/expert.svg)

## Game rules

Choose a difficulty: **Easy** uses 3 digits, **Medium** uses 4, **Hard** uses 5 and **Expert** uses 6. Digits range from 0 to 9 and cannot repeat. A sequence may start with zero.

- **Hit:** a correct digit in the correct position.
- **Near Hit:** a correct digit in a different position.

For example, if the secret is `123` and the guess is `132`, the result is **1 Hit, 2 Near Hits**. The game ends when every digit is in the correct position.

## Visual Studio 2022

1. Install **Desktop development with C++** with the v143 toolset and a recent Windows SDK.
2. Extract the entire archive to a writable folder. Open **CodeBreaker.vcxproj** in Visual Studio.
3. Select **Debug | x64** and press **Ctrl+F5**. All five source files compile as C11.

Alternatively, build from a Developer Command Prompt.

```bat
cl /std:c11 /W4 /TC Source.c game.c storage.c console.c accounts.c /Fe:codebreaker.exe
codebreaker.exe
```

On Linux or macOS use GCC or Clang with libcurl development headers.

```sh
cc -std=c11 -Wall -Wextra -Wpedantic -O2 Source.c game.c storage.c console.c accounts.c -lcurl -o codebreaker
./codebreaker
```

## Playing

Press Enter and choose **3 Local Player** for offline play. Enter a name (1–49 bytes, internal spaces allowed). Use the same spelling and capitalization next time. Set the NO_COLOR environment variable to disable colors. Set NO_ANIMATION=1 for instant output.

| Key | Mode | How it works |
| --- | --- | --- |
| 1 | Classic | Unlimited guesses. Lower scores win. |
| 7 | Challenge | Solve within 10 valid guesses. A miss on the last turn records a loss. |
| 8 | Two players | One player enters a hidden code in the terminal and hands the keyboard to the guesser. |
| 9 | Computer guesses | Think of a code. For each guess type hits and near hits separated by a space, e.g. `1 2`. Inconsistent answers prompt a retry. |

In human guessing modes, type **h** for your last ten guesses, **?** for rules or **q** to return. Invalid guesses and repeats in that history are free. Time updates after input and excludes time spent away from a saved game. Answer **y** after a round to replay at the same difficulty.

Solo games offer **i** to reveal one more leading digit, up to all but the last digit. Each hint adds two points to your score without using a guess. For example, four guesses with one hint score six. Two-player and computer rounds are unranked and end when you leave.

## Profiles and progress

- **S** switches users. **5** signs out. **E** exits.
- Choose **2 Create Account** on the account screen. Pick a unique username and a game-only password (8–72 bytes). On another computer, choose **1 Log In** and then **2 Resume**. Names ignore letter case. Local saves stay separate. Signing in again ends the previous session. Password recovery is unavailable. See [account service details](server/README.md).
- Online solo progress, history, personal bests and streaks follow your account. The leaderboard and display settings stay on each computer.
- **D** toggles color and animation. The choices persist in display.cfg for all players in this folder. Environment overrides take precedence.
- Solo summaries include the solution, guesses, time, hint penalty, personal best and applicable Challenge streak.

- **2** resumes your solo slot. Starting a new solo game asks before replacing it. Pausing or replacing a game does not record a loss.
- **H** in the main menu lists all recorded solo results from oldest to newest. Older entries without time or solution show dashes. During a round **h** still shows recent guesses.
- **0** tracks your current and longest Challenge win streak across all levels. A Challenge loss resets the current streak. Classic, pauses, replaced saves and unranked rounds leave it unchanged.
- **0** shows wins, losses, average guesses per win, best scores per difficulty and achievements for a first win, a hint-free win, winning a challenge and solving Hard or Expert.
- **3** shows the five lowest scores per level, with earlier entries first on ties. **4** clears the shared leaderboard after confirmation. Personal records remain.
- The working directory contains plain-text files. Player names are hex-encoded in filenames for compatibility. Local files offer no authentication or secrecy. Use one game process at a time.
- Each local player has a `player_*.sav` slot and a `player_*.log` results file. Choose **2** after an interruption. The game checks pending writes and automatically tries the matching `.sav.bak` if the main save is missing or damaged. Keep both files together. A legacy `save_game.txt` moves to the first player who resumes it without a personal save. Historical `highscores.txt` entries remain on the leaderboard. Personal statistics start with the new version.

## Implementation and tests

- **game.c / game.h** implement validation, scoring, history and deduction. The computer enumerates up to 151,200 permutations. After the symmetric opening move, the computer compares up to 64 guesses against up to 1,024 evenly spaced possible answers. It minimizes the sum of squared feedback group sizes to reduce the expected number of remaining answers. This is a heuristic. Every consistent miss eliminates at least the current guess.
- **console.c / console.h** handle terminal colors and hidden entry on Windows and POSIX terminals.
- **storage.c / storage.h** manage saves, score records, progress and input validation.
- **accounts.c / accounts.h** handle sign-in and HTTPS synchronization with the [Supabase service](server/README.md).
- **Source.c** runs the menus and game sessions.

After building, run `python3 test_game.py -v` (Windows: `python test_game.py -v`). Set GAME to the executable path if it is in a Visual Studio output directory. Tests use temporary folders. GitHub Actions builds the Visual Studio project on Windows and runs Linux checks with address and undefined behavior sanitizers.

## C tests and benchmark

From the project directory on Linux or macOS run the following commands.

```sh
cc -std=c11 -O2 tests/unit.c game.c -o /tmp/codebreaker-unit
/tmp/codebreaker-unit
```

In a Visual Studio Developer Command Prompt run:
```bat
cl /std:c11 /O2 /TC tests\unit.c game.c /Fe:unit.exe
unit.exe
```

The tests check the full code lists and play 32 evenly spaced solutions per level. Mean guesses from a local Linux run are shown below. Results depend on the sample.

| Level | First remaining code | Sampled strategy |
| --- | ---: | ---: |
| Easy | 5.38 | 5.16 |
| Medium | 5.50 | 5.28 |
| Hard | 5.88 | 5.84 |
| Expert | 6.62 | 6.28 |

![First remaining code compared with sampled solver](docs/review.png)

On this 32-secret sample per level, the largest gain was on Expert (0.34 fewer guesses per game). The two strategies were closest on Hard (0.04). These results describe the selected secrets only.

## Windows releases

[Download the latest Windows build](https://github.com/omerbenguigui/CodeBreaker-Game/releases/latest).
Run the unsigned EXE from a writable folder or extract the ZIP for the game and documentation.
Compare the output of `Get-FileHash .\CodeBreaker-*-win64.exe` with `SHA256SUMS.txt`.

Pull requests targeting main and pushes to main build and test a preview under
**Actions → Windows release → Artifacts**. To publish, update the changelog,
wait for the main checks to pass, then create and push a new tag on the tested
commit. For example, replace the example version with the intended release.

```sh
git fetch origin main
git tag -a vX.Y.Z origin/main -m "Code Breaker X.Y.Z"
git push origin refs/tags/vX.Y.Z
```

Only tags matching `vMAJOR.MINOR.PATCH` publish. The workflow tests the x64
build and verifies checksums before creating a GitHub Release. Use a fresh
version for each release. Existing releases are never overwritten.

---

[More projects by Omer Benguigui](https://github.com/omerbenguigui)
