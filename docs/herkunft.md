# Origin of the pictures

No code and no game files of the original are in this repository. Some values the game keeps only in its program were read there and written into our sources: small tables of numbers and the names of the speaker portraits, for example in `engine/gamedata/rules.cpp`, `engine/game/combat_apoc.cpp` and `engine/ui/speaker_portraits.cpp`. Comments beside them name the address in `silver.exe`. Test `report_no_original_content` checks the sources for machine code and unexplained byte tables, that every picture below `app`, `launcher`, `setup` and `docs` is listed here, and that the setup writes only what it brought itself. `tools/check_files.py` refuses the file types of the game.

The banner, launcher pictures and screenshots show artwork of the original game, see the README.

| Picture | Origin |
|---|---|
| `launcher/art/title.png` | own composition of this project, made by hand from artwork of the game |
| `launcher/art/lettering.png` | own composition of this project, made by hand |
| `launcher/art/spine.png` | own composition of this project, made by hand from artwork of the game |
| `docs/images/banner.jpg` | own composition of this project, made by hand from artwork of the game |
| `docs/images/icon.png` | own composition of this project |
| `app/silver.ico` | own drawing, `tools/make_icon.py` |
| `docs/images/ring-menu.jpg` | screenshot of re-silver running on the player's game data (`tools/shots.py`) |
| `docs/images/dialogue.jpg` | screenshot of re-silver (`tools/shots.py`) |
| `docs/images/fire-ring.jpg` | screenshot of re-silver (`tools/shots.py`) |
| `docs/images/camp-fight.jpg` | screenshot of re-silver (`tools/shots.py`) |
| `docs/images/winter-tomb.jpg` | screenshot of re-silver (`tools/shots.py`) |
| `docs/images/chains.jpg` | screenshot of re-silver (`tools/shots.py`) |
| `docs/images/atro.jpg` | screenshot of re-silver (`tools/shots.py`) |
| `docs/images/deadgate.jpg` | screenshot of re-silver (`tools/shots.py`) |
| `docs/images/world-map.jpg` | screenshot of re-silver (`tools/shots.py`) |
| `docs/images/launcher.png` | screenshot of the re-silver launcher |
| `docs/images/setup.png` | screenshot of the re-silver setup |
| `docs/images/setup-unknown-version.png` | screenshot of the re-silver setup |
| `docs/images/internal-menu-window.png` | screenshot of re-silver |
| `docs/images/mods-room-hint.png` | screenshot of re-silver with the example mod |

The private analysis of the original executable is separate from this repository ([ghidra.md](ghidra.md)): `tools/ghidra.py` reads it, nothing of it is copied here. `tools/check_recomp.py` has nothing to do with the original's code, it checks `.recomp.json` for the listing on recomp.fyi.
