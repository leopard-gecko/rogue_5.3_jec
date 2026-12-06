# Rogue 5.3 JEC

**Rogue 5.3 JEC 006**

Rogue is a computer role-playing game in which you explore a dungeon drawn with text characters, fight monsters, collect items, and try to return to the surface with the Amulet of Yendor.

Rogue 5.3 JEC is a Japanese/English edition of Rogue 5.3 (1983) for modern macOS, Linux, and Windows terminals. It retains Rogue 5.3 gameplay and English wording, and supports input and output of Japanese text, emoji, and other Unicode characters.

[日本語README](README.md)

## Requirements

- macOS (Apple Silicon or Intel), Linux, or Windows 10/11 (x64)
- A UTF-8 terminal with at least 80 columns and 24 rows
- To build from source: a C compiler, GNU make, and a curses library

Windows uses Windows Terminal and the PDCursesMod VT backend.

## Build and launch

From the extracted source directory:

```sh
make
./src/rogue53
```

Platform-specific instructions: [macOS](docs/BUILD_macOS_en.md) / [Linux](docs/BUILD_Linux_en.md) / [Windows](docs/BUILD_Windows_en.md).

On Windows, use `src/rogue53.exe`. Run `make dist.win` in MSYS2 UCRT64 to create a Windows distribution archive.

Use `make info` to inspect build settings or `make clean` to remove build output.

## Install and uninstall

On macOS/Linux, `make install` installs the executable to `/usr/local/bin/rogue53` by default. Use suitable permissions when installing in a system-owned directory.

To install under your home directory:

```sh
make install PREFIX="$HOME/.local"
"$HOME/.local/bin/rogue53"
make uninstall PREFIX="$HOME/.local"
```

You can set `PREFIX` (default `/usr/local`), `BINDIR` (default `$(PREFIX)/bin`), and `DESTDIR` (a staging prefix for packaging). Set `PROG` or `PROGRAM` to change the executable name:

```sh
make PROG=rogue53-ja install PREFIX="$HOME/.local"
make PROG=rogue53-ja uninstall PREFIX="$HOME/.local"
make install DESTDIR=/tmp/rogue53-package PREFIX=/usr/local
```

Uninstall removes the selected executable and its installed English/Japanese manual pages. Save files and score files are never removed, and installing does not create a score file.

## Language options

Choose a language using `ROGUEOPTS`:

```sh
ROGUEOPTS=language=en ./src/rogue53
ROGUEOPTS=language=ja ./src/rogue53
```

`language=auto` is also available. You can change the language using the in-game `o` options screen. Other options, including `name`, `fruit`, and `file`, can be configured through `ROGUEOPTS` or the options screen.

## Basic controls

| Key | Action |
|---|---|
| `h` `j` `k` `l` | Move left, down, up, right |
| `?` | Show the command list |
| `/` | Identify a screen symbol |
| `i` | Show inventory |
| `o` | Change options and language |
| `S` | Save and exit |
| `Q` | Quit the game |

For more controls, see the original [Rogue 5.3 guide](src/rogue.doc) and the [Japanese guide](rogue_ja.txt). Modern manual page templates are provided in [English](rogue.6.en.in) and [Japanese](rogue.6.ja.in). Run `make man` to generate them or `make install` to install them. The original [manual page](src/rogue.6) is also included.

## Saved games and scores

Press `S` to save and exit. The default save file is `rogue53.save` in your home directory.

```sh
./src/rogue53 -r                  # Restore the default saved game
./src/rogue53 /path/to/savefile   # Restore a specified saved game
./src/rogue53 -s                  # Show the scores
```

A saved game is deleted after a successful restore.

The score file `rogue53.scr` is created as needed in the current working directory.

## License

Original Rogue authors: Michael Toy, Ken Arnold, and Glenn Wichman. See [LICENSE](LICENSE) for copyright and redistribution terms.
