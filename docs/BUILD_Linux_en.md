# Build and run on Linux

## Requirements

- A C compiler (GCC or Clang)
- GNU make
- Wide-character ncurses (`ncursesw`) and its development headers
- A UTF-8 locale and terminal with at least 80 columns and 24 rows

On Debian or Ubuntu, install the typical prerequisites with:

```sh
sudo apt update
sudo apt install build-essential libncurses-dev
```

## Build and launch

From the extracted source directory:

```sh
make
./src/rogue53
```

Choose the language with:

```sh
ROGUEOPTS=language=en ./src/rogue53
ROGUEOPTS=language=ja ./src/rogue53
```

The Linux build links against `ncursesw`. If headers or libraries are installed in nonstandard locations, you can override `CPPFLAGS`, `LDFLAGS`, and `CRLIB` as needed:

```sh
make CPPFLAGS=-I/path/to/include CRLIB='-L/path/to/lib -lncursesw'
```

`make man` generates the English and Japanese manual pages. Use `make info` to inspect build settings or `make clean` to remove build output. See the [README](../README_en.md) for controls and saved games.

## Install

`make install` installs the executable to `/usr/local/bin/rogue53` by default, together with English and Japanese manual pages. Use suitable permissions for system-owned directories. To install under your home directory:

```sh
make install PREFIX="$HOME/.local"
"$HOME/.local/bin/rogue53"
make uninstall PREFIX="$HOME/.local"
```

`DESTDIR` supports package staging, and `PROG` or `PROGRAM` changes the executable name. Uninstall leaves save games and score files untouched.
