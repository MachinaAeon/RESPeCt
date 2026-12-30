# RESPeCt

**RESPeCt** is a free, unofficial PC version of *Resident Evil Survivor*
(PlayStation, USA `SLUS-01087` or Europe `SLES-02732`), native on Windows and
Linux. It's built
on a decompilation of the game, not an emulator. It adds full
mouse-and-keyboard aiming, widescreen and high resolutions up to 8x (drawn on
your graphics card or CPU), controller support, HD texture pack support, mod
support, text and menus in English, French, Spanish, Portuguese, Polish and
Russian, RetroAchievements, and quick saves.

It contains **no code or data from the game**. You supply your own copy of
the disc, and RESPeCt installs what it needs from it.

## Playing

1. Download `RESPeCt-<version>-windows-x64.zip` from [Releases](../../releases) and unzip it anywhere.
2. Put your disc image of *Resident Evil Survivor* (USA or European) in the
   same folder as `RESPeCt.exe`. Any of these work:
   - a `.bin` and `.cue` pair
   - a `.chd`
   - the `.zip` they came in
3. Run `RESPeCt.exe`. On first launch it checks the disc image and installs
   the game's data into a `data` folder, about 430 MB. After that you can
   delete your disc image.

The image must be an exact copy of the USA release (`SLUS-01087`) or the
English European one (`SLES-02732`, also with a fan translation applied:
Tío Victor's Spanish, krzys837's Polish or Failing Forward's Russian). The European disc plays at the USA release's full 60 Hz,
and mods, HD textures and quick saves work with it. So far it's only been
tested with translations applied: the untouched English disc should work
too, and RESPeCt says so if it can't read yours. The other European
releases and the Japanese one can't be used. `.iso` files can't be used
either, because they leave out the music and voices. If something's wrong, RESPeCt tells you
what it found.

Everything RESPeCt writes stays in its own folder: settings, saves, the
memory card and the installed data. To uninstall, delete the folder (back up
`saves\` and `memcard1.mcd` first if you want to keep your progress).

Windows may warn that the program is from an unknown publisher, because it
isn't code-signed. Click **More info → Run anyway**.

### With RecompLauncher

RESPeCt is on [RecompLauncher](https://recomplauncher.com/game/respect), with
Easy Setup: install it there, pick your disc image (the `.cue` with its
`.bin`, or a `.chd`), and the launcher checks it and installs the game's data
for you. Its main settings are on the game's page, and your quick saves are
backed up after every session. RESPeCt also supports RecompLauncher's own
achievements (Recomp Achievements), which show up there once a list for the
game is live; RetroAchievements keep working as before.

### On Linux

Download `RESPeCt-<version>-linux-x86_64.tar.gz` from [Releases](../../releases),
unpack it anywhere, put your disc image next to `RESPeCt` and run it. It's a
native build (no Wine or Proton) and draws with your graphics card through
OpenGL 4.3. It needs SDL2 and libcurl, which a Steam Deck
and most distributions already have:

```
sudo apt install libsdl2-2.0-0 libcurl4t64   # Debian, Ubuntu, Mint
sudo dnf install SDL2 libcurl                    # Fedora
```

Everything else works as on Windows; `README.txt` in the download has the
details. The Windows version runs under Proton or Wine too.

### Running slowly?

RESPeCt draws the game with your graphics card (Direct3D 11 on Windows,
OpenGL on Linux), and the picture goes straight to the screen from there:
fast, with resolutions up to 8x. Drawn larger than your screen, the picture
is shrunk to fit and edges come out smooth. If your graphics card can't be
used, or you turn off **Esc › Display › Graphics card**, the CPU draws it
instead. With the CPU the resolution setting matters most: the first start
picks a resolution to suit your CPU, and if the game still can't keep up it
lowers it by itself (with a message). You can change it any time in
**Esc › Display › Resolution**. HD texture packs work with both.

### HD textures (optional)

RESPeCt can use HD texture packs made for the Beetle PSX HW emulator. We
recommend the **[RE Survivor HQ Texture Pack by Leigiboy](https://www.moddb.com/mods/re-survivor-hq-texture-pack/downloads/re-survivor-hq-textures)**
on ModDB. All credit for the pack goes to Leigiboy.

> RESPeCt is not affiliated with Leigiboy or the texture pack in any way.
> If HD textures look wrong in RESPeCt, please
> [open an issue](../../issues) here. It's most likely something RESPeCt
> needs to fix, so please don't contact Leigiboy about it.

1. Download the pack and put the `.rar` in the same folder as `RESPeCt.exe`
   (a `.zip` or `.7z` works too).
2. Start RESPeCt. The first time, it unpacks the pack into a `textures`
   folder (about a minute) and offers to move the archive to the Recycle Bin.

Windows 11 can unpack `.rar` and `.7z` by itself. On Windows 10, unpack the
archive into the RESPeCt folder with 7-Zip or WinRAR first. An unpacked pack
folder works anywhere in the RESPeCt folder, and `texture_pack =` in
`resurv.ini` can point to one somewhere else (such as RetroArch's copy).

**F2** turns HD textures on and off. They show at resolution 2x and higher.

Leigiboy's pack is in English and leaves a few pictures at their original
size. JasonHababou's
**[HD text & languages add-ons](https://www.moddb.com/mods/hd-text-languages-for-respect-resident-evil-survivor)**
add them in HD, in English, French, Spanish or Portuguese. Copy the folder
for your language (`english-hd`, say) into the `mods` folder; they go over
Leigiboy's pack. Use only one at a time.

### Mods (optional)

Files in a `mods` folder next to `RESPeCt.exe` take the place of the
game's, a folder per mod, without touching your disc image: rooms, doors,
effects, items, 2D screens, enemies' textures and animations, music and
voices (WAV), sound effects (WAV), the rooms' music (WAV or sequence),
movies (a picture per frame). The PC version's files work
too (`PSX_DATA`, `Resource`, and its enemies' `.NAB`/`.NAC`), converted to
the PS1's where they differ. An empty `extract` folder next to the exe
gets every original, named the way a mod names it. See
[docs/MODDING.md](docs/MODDING.md).

### Languages (optional)

If your European disc (`SLES-02732`) has Tío Victor's Spanish translation on
it, just play it: the game and RESPeCt's menus are in Spanish. krzys837's
Polish and Failing Forward's Russian translations of that disc work the same
way. Other fan translations of it
may work too (experimental), with the game's own inventory screen. Otherwise,
RESPeCt builds French, Spanish and Portuguese versions as mods, from your own
discs; nothing of them comes with it. In **Esc › Mods**:

- **French:** from the French PAL disc (`SLES-02744`).
- **Spanish:** from the Spanish PAL disc (`SLES-02732`) with
  [Tío Victor](https://tiovictor.romhackhispano.org)'s translation
  (v1.0.1) applied.
- **Portuguese:** RESPeCt's own translation, from your USA disc (there was
  no Portuguese release).

Each goes into the `mods` folder and applies on the next start. RESPeCt adds
what the disc lacks: its option screens, menus and subtitles where the
release had none.

RESPeCt's own menus and messages follow the game's language: Spanish, French,
Brazilian Portuguese, Polish or Russian. **Esc › Display › Language** (`language`) picks one
yourself.

### Achievements (optional)

RESPeCt can earn the [RetroAchievements](https://retroachievements.org)
set made for the original game, in casual mode (RetroAchievements' rule for
decomp and recomp ports: casual only, the existing set as it is). In
`resurv.ini`, set `achievements = 1` and give your account as `ra_user` and
`ra_password`. After it logs in, the password is replaced by a login token.
Unlocks show on screen and are kept in quick saves.

### Controls

| | |
|---|---|
| Mouse | aim; left button fires. In menus it is a pointer: point and click, right click goes back, the wheel scrolls (see below) |
| Esc | in play: the pause menu (resume, items/files/map, quick save and load, settings, quit to title, quit game). Elsewhere: the settings |
| F1 | settings: display, graphics, sound, keys, controller, saves, cheats, mods. The mouse is free while they're open |
| F3 | the achievement list |
| F2 | HD textures on/off (with a texture pack) |
| F5 / F9 | quick save / quick load (F6 / F7 pick the slot) |
| F11 or Alt+Enter | fullscreen |
| F12 | screenshot, as the window shows it (`screenshots` folder); also notes the room and where you stand in `resurv.log`, for reports |

**Title and pause menus:** the title screen has RESPeCt's own menu: New
Game (then Normal or Easy), Load Game, Settings and Quit, plus Continue
(your newest quick save) when you have one, over RESPeCt's own widescreen
title video. Esc in play opens the pause menu. Everything the game's own
options had is in the settings: sound volumes and Mono (Audio), the game's
button layouts Type A/B/C (Controller). The settings' Quit page goes back
to the title or closes RESPeCt.

**Inventory:** Start (Tab) opens RESPeCt's own inventory, in the style of
the original trilogy: condition and the weapon held on the left, the items
in a grid. Double-click or Enter uses or equips, drag one item onto another
(or C) combines, X checks; the wheel and the scroll bar scroll. The FILE tab
lists the files you've found beside the chosen one's pages (Up/Down choose,
Left/Right or the wheel turn pages). The MAP tab frames the game's own map in
the same page (drag it about, the wheel zooms).

**HUD:** RESPeCt's own HUD replaces the game's panels: the condition's
heartbeat trace and word bottom left, the weapon held and its rounds
(loaded / magazine) bottom right, with the grenade launcher's round
beside it. Esc > Mods > RESPeCt's own screens switches the title menu, the
title picture, the inventory and the HUD back to the game's own.

**Aiming reticle:** RESPeCt's own, a dot and four fine arms, replaces the
game's yellow cross. Esc > Mods > RESPeCt reticle switches back.

**Achievements page** (F3): two lists, RetroAchievements and Recomp
Launcher (Left/Right or click to switch). Recomp Launcher's achievements are
earned when RESPeCt is started from Recomp Launcher.

**Controller:** Xbox controllers work out of the box (PlayStation and others
through Steam Input). Left stick moves, right stick aims, RT fires, LT quick
search, A OK/run, B cancel, X reload, LB/RB change weapon, L3 sprint. Hold Y
to fast-forward cutscenes and doors. L3 + R3 opens the settings. Each button can be changed
on the settings' Controller page.

**Mouse in menus** (Esc > Controls, on by default): the title, the options,
the status screen (items, files, map) and the yes / no questions take a
pointer. Click an entry to choose it, right click to go back. The wheel
scrolls the item list, turns the title's and the options' wheels and changes
a value; on the map it zooms, and holding the left button drags the map.
Enter or Tab (Start) opens the status screen (items, files, map); Backspace
(Select) opens the in-game options, and closes them again.

**Skipping and quick turn:** Esc > Game has **Skip door transitions**
(`skip_doors = 1`) and **Skip cutscenes** (`skip_cutscenes = 1`), which
skip by themselves: those frames are not drawn at all, so they pass as fast
as the machine can run the game; the cutscenes the game lets you skip are cut at
once; a pickup or a check you started yourself plays normally. In
widescreen a cutscene shows 4:3, with black at the sides. **Quick turn**
(`quick_turn`, on by default) turns you around when you sprint while
stepping back, as in Resident Evil 3 (keyboard: S, then Shift); Shift held
first doesn't, so a step back in a fight stays a step back.
`quick_turn_gun` does the same with the light gun's Move while aiming keys.

**Exploding heads and lost arms:** Esc > Game & cheats has two settings, both
off by default. With **Exploding heads** (`exploding_heads`), a zombie's head
bursts when a shot at it kills. With **Zombies lose arms** (`arms_off`),
shooting an arm can take it off at the elbow or the shoulder. That one is code
Capcom left unused in the game, with its own odds and damage: each whole arm
gone has the zombie take 35% more.

**Modifiers and the debug menu:** Esc > Game & cheats has four sliders, all
at 100 (the game as Capcom made it) until you move them: **Enemy health**,
**Enemy damage**, **Ammo found** and **Player speed**. **Debug menu** opens
the menu Capcom left on the disc, from the title screen: any stage and room,
the movies. With a modifier changed, or the debug menu used, achievements
are earned in casual mode.

**Frame rate:** Esc > Display has **Show frame rate** and **Frame-time
graph** (`show_fps`, `frame_graph`), both off by default.

**Light gun:** Esc > Controls > Light gun (or `light_gun = 1` in `resurv.ini`) makes the
mouse a GunCon, as the European release plays it. Aim with the cursor and
left click to shoot. Pulling the trigger off screen walks, so right click
or forward walks (held, it runs; two quick pulls step back). Left and right
are the gun's A and B buttons (turn, menus), Start is A+B (status screen)
and Select is A+B with the trigger (map). Light gun sight off hides the
cursor, as on the console or with a light gun that moves the cursor itself.
**Move while aiming** (`light_gun_move = 1`) lets the movement keys or d-pad
walk, sprint and turn while you aim and shoot, which the original can't do;
hold **Left Alt** (the Strafe key) and left and right strafe. Turn off
**Right button walks** (`light_gun_right_walk = 0`) and the right button does
what the Keys page binds it to.

The game's own memory card save (offered after dying) goes on a memory card file
next to the exe.

## How it works

The game's code is decompiled into readable C (`port/decomp/`): all of its
functions, about 4,260, from the kernel and the game's main program to its
menus, enemies and bosses. The C runs natively. A built-in interpreter
(`port/src/interp.c`), which follows exactly the same rules as the project's
static recompiler, stays in for save states made part-way through a function.
Every decompiled function is checked against the original RAM-for-RAM across
dozens of recorded play sessions (`tools/eq/`), so the game plays as it did
on the PlayStation.

The PlayStation hardware is re-created in `port/src/`: the GPU (with a
high-resolution renderer), the geometry coprocessor, sound, the CD drive,
movies and memory cards. Developer notes are in
[docs/DEVELOPMENT.md](docs/DEVELOPMENT.md); how to decompile a function is
in [port/decomp/README.md](port/decomp/README.md).

## Building

No game files are needed to build the release. For Windows you need clang
and a MinGW-w64 sysroot; for Linux, a C compiler and the SDL2 and
libcurl development packages:

```
make -C port windist         # port/build/windist/RESPeCt.exe
make -C port release         # port/build/release/RESPeCt-<version>-windows-x64.zip
make -C port linux           # port/build/dist/RESPeCt
make -C port release-linux   # port/build/release-linux/RESPeCt-<version>-linux-x86_64.tar.gz
make -C port dist            # Linux headless runner, for testing
```

`WIN_SYSROOT` points at the sysroot (default `~/toolchain/sysroot`).

## Credits

- Graphics card renderer (up to 8x), steadier 3D, smooth textures, 24-bit
  colour, the depth and close-up fixes, full-motion mouse turning, and mod
  support (the `mods` folder, the PC version's files, game data as text,
  plugins): **[Trigger117](https://github.com/Trigger117)**
- Light gun mode, mod fixes, the French and Portuguese mods and the Spanish
  mod's additions, HD text add-ons:
  **[JasonHababou](https://github.com/JasonHababou)**
- Polish and Russian translations (read from your own translated disc):
  **krzys837** and **Failing Forward**
- Spanish translation (read from your own translated disc): **Tío Victor**
  (PacoChan, Suikaze Raider, Ortew, TheMarkusBoy, PhOeNiX and IlDucci); not
  affiliated with RESPeCt.
- HD texture pack: [RE Survivor HQ Texture Pack](https://www.moddb.com/mods/re-survivor-hq-texture-pack/downloads/re-survivor-hq-textures)
  by **Leigiboy** (separate download; not affiliated with RESPeCt).

## Legal

RESPeCt is an unofficial fan project. It is not affiliated with, endorsed or
sponsored by Capcom. *Resident Evil* and *Resident Evil Survivor* are
trademarks of Capcom Co., Ltd. This repository and the release contain no
game code, graphics, sound or other data from the game. You need your own
legally obtained copy.

## License

RESPeCt is free software, released under the
[GNU General Public License v3.0](LICENSE). You may use, change and share it.
If you distribute a modified version, it must also be under the GPL with its
source code available.

Third-party libraries (in `port/third_party/`, used to read CHD and ZIP
files, and rcheevos for RetroAchievements) keep their own licenses; see
[port/release/THIRD_PARTY_LICENSES.txt](port/release/THIRD_PARTY_LICENSES.txt).
