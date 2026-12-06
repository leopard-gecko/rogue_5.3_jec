# Building Rogue 5.3 JEC on Windows

Use Windows 10/11 (x64), MSYS2 UCRT64, and the PDCursesMod VT backend. Windows Terminal is recommended. There is no separate WinCon backend.

## Prerequisites

Install [MSYS2](https://www.msys2.org/), open **MSYS2 UCRT64**, and update:

```sh
pacman -Syu
```

Reopen UCRT64 if instructed, then install:

```sh
pacman -S --needed make mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-binutils mingw-w64-ucrt-x86_64-pdcurses
```

## Build and release

From the extracted source root:

```sh
make
make dist.win
```

The executable is `src/rogue53.exe`; the normal-game release is `src/rogue53_006_windows.zip`. You can also run `make` or `make dist.win` from `src`. To change the executable name, use `make PROGRAM=rogue53-custom` (or `PROG=...`) and `make dist.win PROGRAM=rogue53-custom`. Clean objects or select a fresh `BUILD_DIR` if changing compile settings.

Use `make wizard` for a private wizard-enabled executable; that executable is not included in the normal release archive.

## Running

In PowerShell:

```powershell
.\rogue53.exe
$env:ROGUEOPTS = 'language=en'
.\rogue53.exe -s
```

The default save file `rogue53.save` is in the user profile directory; `rogue53.scr` is created as needed in the working directory. `S` saves; `-r` restores and consumes a successfully restored save.

The EXE embeds a multi-resolution Windows icon, and the PDCursesMod VT library is linked statically. See the bundled `README_en.txt` for gameplay-launch details.
