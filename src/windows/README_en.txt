Rogue 5.3 JEC 001 — Windows Edition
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

ROGUEOPTS
Set startup options through the ROGUEOPTS environment variable. Separate
multiple settings with commas. For example, to enable both jump and
terse, run the following commands in Windows Terminal (PowerShell):

  $env:ROGUEOPTS = 'jump,terse'
  .\rogue53.exe

In Command Prompt (cmd.exe), use:

  set "ROGUEOPTS=jump,terse"
  rogue53.exe

The commands above affect only games launched from the current terminal.

To keep the settings for future launches, add a Windows user environment
variable (no administrator privileges are required):

  1. Search the Start menu for "environment variables" and open the
     environment variable settings.
  2. Under "User variables", select "New".
  3. Set the variable name to ROGUEOPTS and its value to jump,terse.

Alternatively, save the user variable from PowerShell:

  [Environment]::SetEnvironmentVariable('ROGUEOPTS', 'jump,terse', 'User')

Open a new terminal before starting the game. Existing terminal sessions
do not automatically inherit changes to user environment variables.

SAVE FILES AND SCORES
The default saved game is rogue53.save in your Windows user profile.
Scores are kept in rogue53.scr in the program's working directory.
After you successfully resume a saved game, its save file is deleted.
Back up important saves before moving or overwriting them.

DOCUMENTS
rogue_ja.txt: Japanese guide
rogue_en.txt: English guide
LICENSE.txt: Copyright and redistribution terms

To build from source, consult docs/BUILD_Windows_en.md
in the source distribution.
