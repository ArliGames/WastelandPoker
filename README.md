# Wasteland Poker: the source code

Wasteland Poker is a poker table for settlements in Fallout 4 (1.11.240, F4SE 0.7.9), by ArliGames. This is the source of `WastelandPoker.dll`.

**To play, you don't need anything from here.** Get the mod from [its page on Nexus Mods](https://www.nexusmods.com/fallout4/mods/113208).
Questions and bug reports are welcome there too.

Each version here has its tag (`v1.0.0` and so on), with the source that version's DLL was built from.

## License

Read [NOTICE.txt](NOTICE.txt): who made it, what the license covers and what it doesn't. In short: this code is under the GNU General
Public License, version 3 ([LICENSE](LICENSE)), with the exceptions of CommonLibF4 ([EXCEPTIONS](EXCEPTIONS)) and the additional terms
in NOTICE.txt: keep the notice, name the author, don't pass it off as your own.

The mod's texts, models, cards, pictures, animations and sounds are not in here and not under that license.

## Libraries

In the versions used, each with its own license beside it:

| Folder | Library | License |
|---|---|---|
| `lib/commonlibf4` | libxse/commonlibf4 | GPL-3.0 with exceptions |
| `lib/commonlibf4/lib/commonlib-shared` | libxse/commonlib-shared | GPL-3.0 with exceptions |
| `extern/spdlog` | gabime/spdlog 1.16.0 | MIT |

## Building

Visual Studio 2022 (or its Build Tools) with C++, and CMake 3.24 or newer:

```
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release
```

The result is `build/Release/WastelandPoker.dll`.

The scripts in `tools` made the tables in `src` (`*.inc`) from the game's own files. They need those; the DLL builds without running
them.
