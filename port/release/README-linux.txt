RESPeCt - Resident Evil Survivor PC port, for Linux
===================================================

RESPeCt is a fan-made PC version of Resident Evil Survivor (PlayStation,
USA) with mouse aiming, widescreen and high resolutions. It's free, and it
contains nothing from the game: it plays your own copy of the disc. This is
the native Linux version (x86-64).

SETTING UP
----------
1. Needs a recent distribution (glibc 2.38 or newer: Linux Mint 22,
   Ubuntu 24.04, Fedora 39 and later) with SDL2, SDL2_ttf and libcurl.
   On Mint / Ubuntu:
       sudo apt install libsdl2-2.0-0 libsdl2-ttf-2.0-0 libcurl4t64
   On Fedora:
       sudo dnf install SDL2 SDL2_ttf libcurl
   The text uses the DejaVu Sans font in the fonts folder; a font.ttf of
   your own next to the program is used instead if you put one there.
2. Unpack this folder anywhere you like.
3. Put your disc image of Resident Evil Survivor (USA, SLUS-01087) in the
   same folder (the .bin and .cue, or a .chd), then run ./RESPeCt, or give
   its path: ./RESPeCt /path/to/survivor.cue

The disc image must be an exact copy of the USA release. resurv.ini,
resurv.log, saves/, mods/ and screenshots/ are made next to the program.
The Windows version's resurv.ini, quick saves and mods work here too.

GRAPHICS
--------
The graphics card draws the game (OpenGL 4.3: Mesa's radeonsi or iris, or
NVIDIA's driver), up to 8x, and the picture goes to the screen straight
from it. Without a card that can, resurv.log says why and the processor
draws it (up to 4x). Esc > Display has the resolution, widescreen, field
of view, brightness and vsync; Esc > Graphics the smooth textures, 24-bit
colour, HD textures, the smooth camera and smooth movement.

HD TEXTURES (OPTIONAL)
----------------------
RESPeCt can use HD texture packs made for the Beetle PSX HW emulator, such
as Leigiboy's "RE Survivor HQ Texture Pack" (downloaded separately from
ModDB:
https://www.moddb.com/mods/re-survivor-hq-texture-pack/downloads/re-survivor-hq-textures).
All credit for the pack goes to Leigiboy; RESPeCt isn't affiliated with
the pack, so report HD texture problems to us on GitHub
(github.com/MachinaAeon/RESPeCt/issues), not to Leigiboy.

Put the pack's folder (any name; images a few folders down are found) or
the .zip/.rar/.7z it came in next to the program. An archive is unpacked
once into a "textures" folder. A .rar needs unrar or 7-Zip with its RAR
part (on Mint / Ubuntu: sudo apt install 7zip-rar), a .7z needs 7zip. F2
turns HD textures on or off; they show at 2x and higher.

Leigiboy's pack is in English and leaves a few pictures at their original
size. JasonHababou's "HD text & languages" add-ons (ModDB:
https://www.moddb.com/mods/hd-text-languages-for-respect-resident-evil-survivor)
add them in HD, in English, French, Spanish or Portuguese: copy the folder
for your language (english-hd, say) into the "mods" folder, one at a time.
They go over Leigiboy's pack. Their archive isn't a texture pack itself, so
don't unpack it into this folder.

MODS
----
As on Windows: one folder per mod in "mods", and the PC version's files
work too. Esc > Mods switches them on and off and builds the Spanish,
French and Portuguese mods from your own discs (it opens a file dialog
with zenity or kdialog; without either:
    ./RESPeCt --build-mod spanish|french|portuguese /path/to/disc.cue).
More in docs/MODDING.md on the RESPeCt page.

HD MOVIES (OPTIONAL)
--------------------
Esc > Mods > "Build the HD movies mod" makes the game's movies four times
as sharp, from your own disc and on your own graphics card (NVIDIA, AMD or
Intel, with Vulkan). The button shows how far it is and stops it.
Stopped, or with the game closed, it goes on from there the next time you
press it.

Wait at the title screen until it's done before you play: it works the
graphics card hard, and the game runs slowly meanwhile, very slowly on a laptop or a
PC without a graphics card of its own. It takes about 15 minutes on a laptop
with a Radeon 680M; a separate graphics card should be quicker.

It needs about 2 GB of free space while it works. The movies go into
mods/hd-movies and show from the next start; switch them off on the Mods page, or delete the folder. Your quick
saves keep working either way. The work is done by Real-ESRGAN, in the
"upscaler" folder that came with RESPeCt: keep it next to the program.
It needs your card's Vulkan driver and libgomp (most systems have both).
Without the window: ./RESPeCt --build-hd-movies /path/to/disc.cue

ACHIEVEMENTS (OPTIONAL)
----------------------
RESPeCt can earn the RetroAchievements (retroachievements.org) set made for
the original game, in casual mode. In resurv.ini set achievements = 1 and
give your account as ra_user and ra_password; after it logs in, the
password is replaced by a login token. Each unlock pops up with its badge,
and F3 (or the settings' Achievements page) lists them all with your
progress.

CONTROLS
--------
Mouse: aim and shoot (left button). In menus the mouse is a pointer: click
an entry to choose it, right click to go back; the wheel scrolls lists,
turns the menu wheels and zooms the map, which the left button drags.
  Esc         in play: the pause menu (resume, items, quick save/load,
              settings, quit to title, quit game); elsewhere the
              settings
  F1          settings; the mouse is free while they're open
  F2          HD textures on/off (with a texture pack)
  F3          the achievement list
  F5 / F9     save / load a quick save; F6 / F7 pick the slot
  F11         fullscreen (or Alt+Enter)
  F12         screenshot (screenshots folder)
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
Controller (Xbox, PlayStation and others SDL knows): left stick moves,
right stick aims, RT fires, LT quick search, A OK / run, B cancel, X
reload, LB / RB change weapon, L3 sprint, hold Y to fast-forward. L3 + R3
opens the settings. Keys and controller buttons can be changed in the
settings (Keys and Controller pages).
Esc > Game has Skip door transitions and Skip cutscenes, which skip them
by themselves (the cutscenes the game lets you skip are cut at once), and
Quick turn: sprint while stepping back turns you around, as in Resident
Evil 3 (keyboard: S + Shift).
Light gun: Esc > Controls > Light gun plays as the European release did with
a G-Con 45, with the mouse as the gun: aim with the cursor, left button
shoots, right button walks forward (hold to run, twice quickly to step
back), left and right turn and move through menus. PC light guns that move
the mouse cursor should work the same way. Move while aiming lets the
movement keys or d-pad walk, sprint and turn while you aim and shoot, which
the original can't do; hold Left Alt (the Strafe key) and left and right
strafe. Right button walks can be turned off, so the right button does what
the Keys page binds it to.

CREDITS
-------
Graphics card renderer (up to 8x), steadier 3D, smooth textures, 24-bit
colour, the depth and close-up fixes, full-motion mouse turning, and mod
support: Trigger117 (github.com/Trigger117).
Light gun mode, mod fixes, the French and Portuguese mods and the Spanish
mod's additions: JasonHababou (github.com/JasonHababou).
HD texture pack (separate download): Leigiboy.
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
