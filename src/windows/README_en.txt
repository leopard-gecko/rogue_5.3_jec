Rogue 5.3 JEC 006 — Windows Edition
==================================

Rogue 5.3 JEC is a bilingual Japanese/English edition based on the 1983
Rogue 5.3 game. Find the Amulet of Yendor and return from the dungeon alive.

REQUIREMENTS
Windows 10/11 x64. Windows Terminal is recommended. Use a console at least
80 columns by 24 rows.

STARTING THE GAME
Double-click rogue53.exe, or run it from Windows Terminal. A direct launch
with a default saved game offers a resume/new/choose-file/quit menu.
From PowerShell:

  .\rogue53.exe           Start a new game
  .\rogue53.exe -r        Resume the default save
  .\rogue53.exe -s        Show scores
  .\rogue53.exe FILE      Resume the named save

CONTROLS
Use h/j/k/l to move, i for inventory, o for options, S to save and exit,
and Q to quit. See the original English guide, rogue_en.txt.

LANGUAGE
Choose Japanese/English from the in-game o options menu. In PowerShell,
use the ROGUEOPTS environment variable, for example:

  $env:ROGUEOPTS = 'language=en'
  .\rogue53.exe

Use language=ja for Japanese, language=auto for OS-based selection.
From Command Prompt, use set "ROGUEOPTS=language=en".

SAVE FILES AND SCORES
The default saved game is rogue53.save in your Windows user profile.
Scores are kept in rogue53.scr in the program's working directory.
A successfully restored saved game is consumed. Back up important saves
before moving or overwriting them.

DOCUMENTS
rogue_ja.txt: Japanese guide
rogue_en.txt: Original English guide
LICENSE.txt: Copyright and redistribution terms

The original guide uses UNIX-style command examples; on Windows use the
commands above. To build from source, consult docs/BUILD_Windows_en.md
in the source distribution.
