# Build and run on macOS

Rogue 5.3 JEC supports macOS on Apple Silicon (arm64) and Intel (x86_64).

## Requirements

- A UTF-8 terminal with at least 80 columns and 24 rows
- Xcode Command Line Tools (C compiler and make)

Install Command Line Tools if needed:

```sh
xcode-select --install
```

## Build and launch

From the extracted source directory:

```sh
make
./src/rogue53
```

The build uses the system curses library; no additional build arguments are normally needed.

To select a language:

```sh
ROGUEOPTS=language=en ./src/rogue53
ROGUEOPTS=language=ja ./src/rogue53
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
