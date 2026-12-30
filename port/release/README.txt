RESPeCt - Resident Evil Survivor PC port
========================================

RESPeCt is a fan-made PC version of Resident Evil Survivor (PlayStation)
with mouse aiming, widescreen and high resolutions. It's free, and it
contains nothing from the game: it plays your own copy of the disc.

SETTING UP
----------
1. Unzip this folder anywhere you like.
2. Put your disc image of Resident Evil Survivor (USA, SLUS-01087, or
   Europe, SLES-02732) in the same folder as RESPeCt.exe. Any of these work:
     - the .bin and .cue files
     - a .chd file
     - the .zip they came in
3. Run RESPeCt.exe. It finds the disc image, checks it, and
   installs the game's data into a "data" folder next to it (about 430 MB,
   one time only). After that your disc image isn't needed: you can delete
   it, and the game starts straight away from then on.

The disc image must be an exact copy of the USA release or the English
European one (SLES-02732, also with Tío Victor's Spanish translation
applied: the game and RESPeCt's menus are then in Spanish, or
krzys837's Polish or Failing Forward's Russian one). So far the
European one has only been tested with the translation applied; the
untouched English disc should work too. The other
European releases, the Japanese one, and .iso files (which leave out the
music and voices) can't be used; the game tells you if that's what it found.

RESPeCt's own menus follow the game's language (Spanish, French, Brazilian
Portuguese, Polish, Russian); Esc > Display > Language picks one yourself.

HD TEXTURES (OPTIONAL)
----------------------
RESPeCt can use HD texture packs made for the Beetle PSX HW emulator. We
recommend Leigiboy's "RE Survivor HQ Texture Pack", downloaded separately
from ModDB:
  https://www.moddb.com/mods/re-survivor-hq-texture-pack/downloads/re-survivor-hq-textures
All credit for the pack goes to Leigiboy. RESPeCt isn't affiliated with
Leigiboy or the pack in any way. If HD textures look wrong in RESPeCt,
please report it to us on GitHub (github.com/MachinaAeon/RESPeCt/issues):
it's most likely something RESPeCt needs to fix, so please don't contact
Leigiboy about it.

To use it, put the pack's .rar (or .zip/.7z) in the same folder as
RESPeCt.exe and start the game. The first time, RESPeCt unpacks it into a
"textures" folder (about a minute) and offers to move the archive to the
Recycle Bin. Windows 11 can unpack .rar and .7z by itself; on Windows 10,
unpack the archive into this folder with 7-Zip or WinRAR instead. An
already unpacked pack folder works too, anywhere in this folder, and
"texture_pack =" in resurv.ini can point to one elsewhere (such as
RetroArch's copy).

F2 turns HD textures on or off (also Esc > Graphics). They show at resolution
2x and higher. Entering a new room, a texture can show at its original
resolution for a moment while its HD image loads.

Leigiboy's pack is in English and leaves a few pictures at their original
size. JasonHababou's "HD text & languages" add-ons (ModDB:
https://www.moddb.com/mods/hd-text-languages-for-respect-resident-evil-survivor)
add them in HD, in English, French, Spanish or Portuguese: copy the folder
for your language (english-hd, say) into the "mods" folder, one at a time.
They go over Leigiboy's pack. Their archive isn't a texture pack itself, so
don't unpack it into this folder.

RUNNING SLOWLY?
---------------
RESPeCt draws the game with your graphics card (Direct3D 11), and the
picture goes straight to the screen from there: fast, with resolutions
up to 8x. Drawn larger than your screen, the picture is shrunk to fit and
edges come out smooth. If your graphics card can't be used, or you turn
off Esc > Display > Graphics card, the CPU draws it instead. With the CPU
the resolution setting matters most: the first start picks a resolution
to suit your CPU, and if the game still can't keep up it lowers it by
itself (with a message). You can change it any time in Esc > Display >
Resolution: 1x is the PlayStation's own, 2x is four times the work, 4x
sixteen. HD texture packs work on both, and add a little more work.
On Linux there's a native version (a separate download), which draws with
the graphics card through OpenGL; this one works through Proton or Wine too.

SMOOTH CAMERA
-------------
The game runs at 30 frames a second. With the graphics card, Esc > Graphics
> Smooth camera draws turning and walking at your screen's refresh rate
(60, or 120, 144, 240 on faster screens): the last picture is drawn again
for every refresh from where the camera is by then. Smooth movement, below
it, does the same for enemies, people, doors, smoke, blood and fades: each is
put between where it was and where the game has it next. An explosion's own
pictures still change 30 times a second. Both are experimental and off by
default, and Smooth movement needs Steady 3D (on by default).

MODS
----
Files in a "mods" folder next to RESPeCt.exe take the place of the game's,
one folder per mod, without changing your disc image: rooms, doors,
effects, items, 2D screens, enemies' textures and animations, music and
voices (WAV), sound effects (WAV), the rooms' music (WAV or sequence),
movies (a picture per frame). The PC version's files work too. To start, make an empty "extract" folder next to RESPeCt.exe and run
the game once: every original is written there, named the way a mod
names it. mods\README.txt (made on the first start) says the rest; the
game says on start how many files it used, and resurv.log why any wasn't.
More in docs/MODDING.md on the RESPeCt page.

Spanish text: if you have the Spanish PAL disc (SLES-02732 with the Tío
Victor translation, v1.0.1, applied), Esc > Mods > "Build the Spanish mod
from a PAL disc" and pick its .cue, .bin or .chd. Its Spanish text, font,
pictures and menu words are made into mods\espanol from your own disc
(nothing of it comes with RESPeCt) and apply on the next start. RESPeCt
adds its own: the option screens' pictures in Spanish, the files' names,
the option buttons' words, the story before a new game and the movies'
subtitles. Still in English: the credits.

The Spanish translation is the work of Tío Victor (see CREDITS). They are
not affiliated with RESPeCt in any way and have not endorsed it. Their
translation was made for the PlayStation, so if something in the Spanish
mod goes wrong in RESPeCt, it's our side: please report it on our GitHub
(github.com/MachinaAeon/RESPeCt/issues).

French text: if you have the French PAL disc (SLES-02744), Esc > Mods >
"Build the French mod from a PAL disc" and pick its .cue, .bin or .chd.
Its French messages, item names and descriptions, files, maps, status
screen, door messages, results screen, title messages and the movies with
French subtitles are made into mods\francais from your own disc (nothing
of it comes with RESPeCt) and apply on the next start. The French menus,
story text, files' pages and YOU DIED come from the USA disc itself, which
has them, laid out as the French release does, and the voices get their
French subtitles. The option menus' words and the inventory's labels are
RESPeCt's own French. Still in English: the credits.

Portuguese text: there's no Portuguese release, so RESPeCt has its own
translation. Esc > Mods > "Build the Portuguese mod" and pick your USA
disc's .cue, .bin or .chd: the texts, the movies' subtitles and the menus'
pictures and letters are made into mods\portugues from your own disc, and
apply on the next start.

ACHIEVEMENTS (OPTIONAL)
----------------------
RESPeCt can earn the RetroAchievements (retroachievements.org) set made for
the original game, in casual mode (RetroAchievements' rule for decomp and
recomp ports: casual only, the existing set as it is). In resurv.ini set
achievements = 1 and give your account as ra_user and ra_password. After it
logs in, the password is replaced by a login token. Each unlock pops up
with its badge, and F3 (or the settings' Achievements page) lists them all
with your progress. Unlocks are kept in quick saves.

CONTROLS
--------
Mouse: aim and shoot (left button). In menus the mouse is a pointer: click
an entry to choose it, right click to go back; the wheel scrolls lists,
turns the menu wheels and zooms the map, which the left button drags. Keys can be changed in the settings.
  Esc         in play: the pause menu (resume, items, quick save/load,
              settings, quit to title, quit game); elsewhere the
              settings
  F1          settings: display, graphics, sound, keys, controller,
              saves, cheats, mods. The mouse is free while they're open.
  F2          HD textures on/off (with a texture pack)
  F3          the achievement list
  F5 / F9     save / load a quick save; F6 / F7 pick the slot
  F11         fullscreen (or Alt+Enter)
  F12         screenshot (screenshots folder, captions included)
Title screen: RESPeCt's own menu (New Game, then Normal or Easy; Load
Game, Settings, Quit, and Continue = your newest quick save, when you have
one) over its own widescreen title video. The game's own options are all
in the settings: volumes and Mono (Audio), the game's button layouts Type
A/B/C (Controller).
Inventory: Start (Tab) opens RESPeCt's own, in the style of the original
trilogy. Double-click or Enter: use / equip; drag one item onto another or
C: combine; X: check; the wheel scrolls. FILE: the files found and their
pages (Up/Down: choose; Left/Right or the wheel: turn). MAP: the game's map
in the same page (drag: move it; wheel: zoom).
HUD: RESPeCt's own (the condition's trace bottom left, the weapon and its
rounds bottom right).
Esc > Mods > RESPeCt's own screens brings back the game's title menu,
title picture, inventory, HUD or aiming reticle.
Controller (Xbox controllers; PlayStation and others through Steam Input):
  Left stick / d-pad  move and strafe (menus: move the cursor)
  Right stick         look and aim
  RT fire, LT quick search, A OK / run, B cancel, X reload,
  LB / RB previous / next weapon, Start pause, Back select, L3 sprint
  (stays on until you stop), R3 circle. Hold Y to fast-forward cutscenes
  and doors.
  Esc > Game has Skip door transitions and Skip cutscenes, which do that by
  themselves (the cutscenes the game lets you skip are cut at once), and
  Exploding heads and Zombies lose arms (Esc > Game & cheats, off by
  default): a zombie's head bursts when a shot at it kills; shooting an
  arm can take it off, with code Capcom left unused in the game.
  Quick turn: sprint while stepping back turns you around, as in
  Resident Evil 3 (keyboard: S + Shift).
  L3 + R3 opens the settings: LB / RB pages, d-pad choose and change,
  A change, B close. Each button can be changed on the settings'
  Controller page.
  The controller vibrates as a DualShock would (firing, attacks, events):
  Esc > Controller > Vibration sets how strongly.
Light gun: Esc > Controls > Light gun plays as the European release did with a G-Con
45, with the mouse as the gun: aim with the cursor, left button shoots,
right button walks forward (hold to run, twice quickly to step back), A and
B turn and move through menus. PC light guns that move the mouse cursor
should work the same way. Light gun sight shows or hides the sight. Move
while aiming lets the movement keys or d-pad walk, sprint and turn while
you aim and shoot, which the original can't do; hold Left Alt (the Strafe
key) and left and right strafe. Right button walks can be turned off, so
the right button does what the Keys page binds it to.
The game's own memory card save (offered after you die) goes on a memory
card file next to the exe.

FILES IT MAKES
--------------
data\ (the installed game data), resurv.ini (settings), resurv.log (a log, helpful for bug reports),
memcard1.mcd (memory card), saves\ (quick saves).

SOMETHING WRONG?
----------------
Press F12 when you see it: that saves a screenshot, and notes the room and
where you're standing in resurv.log. Then close the game and send
resurv.log with your report (github.com/MachinaAeon/RESPeCt/issues). It has
your PC's parts, your changed settings, and any crash or freeze; it leaves
out your PC user name and passwords. After a crash, starting the game again
is fine: the last run's end is kept in the new log.

CREDITS
-------
Graphics card renderer (up to 8x), steadier 3D, smooth textures, 24-bit
colour, the depth and close-up fixes, full-motion mouse turning, and mod
support: Trigger117 (github.com/Trigger117).
Light gun mode, mod fixes, the French and Portuguese mods and the Spanish
mod's additions: JasonHababou (github.com/JasonHababou).
HD texture pack (separate download): Leigiboy.
Polish and Russian translations (read from your own translated discs):
krzys837 and Failing Forward.

Spanish translation (read from your own translated Spanish PAL disc): Tío
Victor (tiovictor.romhackhispano.org): PacoChan, Suikaze Raider, Ortew,
TheMarkusBoy, PhOeNiX and IlDucci. All credit for the translation is
theirs; they are not affiliated with RESPeCt.

LEGAL
-----
RESPeCt is an unofficial fan project. It is not affiliated with, endorsed
or sponsored by Capcom. Resident Evil and Resident Evil Survivor are trademarks
of Capcom Co., Ltd. No game code, graphics, sound or other data from the game
is included; you need your own legally obtained copy of the game.

RESPeCt is free software: you can redistribute it and/or modify it under
the terms of the GNU General Public License, version 3 (see LICENSE.txt).
It comes with no warranty. Its source code is published alongside each
release.

Third-party components and their licenses: see THIRD_PARTY_LICENSES.txt.
