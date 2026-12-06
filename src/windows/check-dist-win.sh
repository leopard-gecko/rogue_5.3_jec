#!/bin/sh
# Validate a Windows binary distribution without touching player data.
set -eu
if [ "$#" -ne 1 ]; then
    echo 'Usage: sh windows/check-dist-win.sh ZIPFILE [PROGRAM]' >&2
    exit 2
fi
archive=$1
program=${2:-rogue53}
case "$program" in ''|*[!A-Za-z0-9_-]*) echo 'Invalid executable name' >&2; exit 2 ;; esac
for tool in bsdtar objdump sed grep sort mktemp; do
    command -v "$tool" >/dev/null 2>&1 || { echo "Missing tool: $tool" >&2; exit 1; }
done
test -s "$archive" || { echo "Missing release archive: $archive" >&2; exit 1; }
root='Rogue 5.3'
stage=$(mktemp -d)
trap 'rm -rf "$stage"' EXIT HUP INT TERM
bsdtar -tf "$archive" | sed -e 's|^\./||' -e 's|/$||' | LC_ALL=C sort > "$stage/actual"
{
  printf '%s\n' "$root"
  printf '%s\n' "$root/$program.exe" "$root/README_ja.txt" \
    "$root/README_en.txt" "$root/rogue_ja.txt" \
    "$root/rogue_en.txt" "$root/LICENSE.txt"
} | LC_ALL=C sort > "$stage/expected"
# The manifests are newline-delimited text. Use shell comparison here so
# release validation needs no separate diffutils package.
if [ "$(cat "$stage/actual")" != "$(cat "$stage/expected")" ]; then
    echo 'Windows ZIP manifest differs:' >&2
    echo 'Expected:' >&2
    cat "$stage/expected" >&2
    echo 'Actual:' >&2
    cat "$stage/actual" >&2
    exit 1
fi
bsdtar -xf "$archive" -C "$stage"
exe="$stage/$root/$program.exe"
test -s "$exe"
# Windows x64 PE and no external MSYS2/MinGW/PDCurses runtime DLLs.
objdump -f "$exe" | grep -Fq 'pei-x86-64'
objdump -p "$exe" | sed -n 's/^[[:space:]]*DLL Name:[[:space:]]*//p' > "$stage/dlls"
test -s "$stage/dlls" || { echo 'No PE DLL imports found' >&2; exit 1; }
while IFS= read -r dll; do
    lower=$(printf %s "$dll" | tr '[:upper:]' '[:lower:]')
    case "$lower" in
      advapi32.dll|bcrypt.dll|comctl32.dll|comdlg32.dll|crypt32.dll|gdi32.dll|imm32.dll|kernel32.dll|kernelbase.dll|msvcrt.dll|ntdll.dll|ole32.dll|oleaut32.dll|psapi.dll|rpcrt4.dll|secur32.dll|shell32.dll|shlwapi.dll|ucrtbase.dll|user32.dll|version.dll|winmm.dll|ws2_32.dll|api-ms-win-*.dll|ext-ms-*.dll) ;;
      *) echo "Non-system DLL dependency: $dll" >&2; exit 1 ;;
    esac
done < "$stage/dlls"
# Check that the distributed binary (not a separately built EXE) works in
# both language modes and creates the correct program-specific score file.
mkdir "$stage/smoke"
(
  cd "$stage/smoke"
  ROGUEOPTS=language=en "$exe" -s > en.txt
  grep -Fq 'Top ' en.txt
  test -e "$program.scr"
  if [ "$program" != rogue ]; then test ! -e 'rogue.scr'; fi
  ROGUEOPTS=language=ja "$exe" -s > ja.txt
  grep -Fq 'トップ' ja.txt
  test -e "$program.scr"
  test ! -e "$program.save"
)
# The binary release must contain no wizard/password program, build logs,
# personal scores or saved games; the exact manifest check covers those.
echo "Verified: $archive (normal EXE, six files, system DLLs, Japanese/English score)"
