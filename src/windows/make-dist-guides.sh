#!/bin/sh
# Produce Windows command examples for the two guides packaged by dist.win.
# The Unix/source guides themselves remain unchanged.
set -eu
if [ "$#" -ne 4 ]; then
    echo 'Usage: sh windows/make-dist-guides.sh JAPANESE_GUIDE ENGLISH_GUIDE OUTPUT_DIR PROGRAM.exe' >&2
    exit 2
fi
ja_source=$1
en_source=$2
out=$3
exe=$4
case "$exe" in
    ''|*[!A-Za-z0-9_.-]*|*.exe.exe) echo 'Invalid Windows executable name' >&2; exit 2 ;;
esac
test -r "$ja_source" && test -r "$en_source"
mkdir -p "$out"

# Change only the command lines and Windows-specific save-file description.
# Fail if a source guide changes such that the expected examples disappear.
awk -v exe="$exe" '
    /^          rogue53 -r$/ {
        print "          .\\" exe " -r"; resume++; next
    }
    /^          rogue53 save_file$/ {
        print "          .\\" exe " save_file"; named++; next
    }
    /^   \$ export ROGUEOPTS="jump,noterse,name=ブルー・ミーニー"$/ {
        print "   PS> $env:ROGUEOPTS = '\''jump,noterse,name=ブルー・ミーニー'\''";
        opts++; next
    }
    /^   \$ export ROGUEOPTS="language=ja"$/ {
        print "   PS> $env:ROGUEOPTS = '\''language=ja'\''";
        lang++; next
    }
    /^   \$ rogue53$/ {
        print "   PS> .\\" exe; start++; next
    }
    /^          % rogue53 -s$/ {
        print "          .\\" exe " -s"; scores++; next
    }
    /^file\[~\/rogue53.save\]（セーブファイル名）$/ {
        print "file[rogue53.save]（セーブファイル名）";
        print "      既定のセーブファイルはWindowsのユーザープロファイル";
        print "      フォルダ内に保存される。セーブからの再開に成功する";
        print "      と、そのセーブファイルは削除される。";
        in_file=1; file++; next
    }
    in_file {
        if ($0 == "") { in_file=0; print "" }
        next
    }
    { print }
    END {
        if (resume != 1 || named != 1 || opts != 1 || lang != 1 ||
            start != 1 || scores != 1 || file != 1 || in_file) {
            print "Japanese guide: Windows substitution patterns did not all match." > "/dev/stderr"
            exit 1
        }
    }
' "$ja_source" > "$out/rogue_ja.txt"

# The original English typeset guide uses backspace overstrikes for headings.
# Strip them before editing the plain-text copy used in the Windows ZIP.
sed -e ':again' -e 's/.\x08//g' -e 't again' "$en_source" |
awk -v exe="$exe" '
    /^               % rogue save_file$/ {
        print "               .\\" exe " save_file"; named++; next
    }
    /^               % rogue -r$/ {
        print "               .\\" exe " -r"; resume++; next
    }
    /off, and the name is set to "Blue Meanie", use the command$/ {
        print $0 "[5]"; marker++; next
    }
    /^   % setenv ROGUEOPTS "jump,noterse,name=Blue Meanie"\[5\]$/ {
        print "   PS> $env:ROGUEOPTS = '\''jump,noterse,name=Blue Meanie'\''";
        opts++; next
    }
    /^   \[5\] For those of you who use the bourne shell,/ {
        print "   [5] In Command Prompt (cmd.exe), use instead:";
        print "   > set \"ROGUEOPTS=jump,noterse,name=Blue Meanie\"";
        skip_footnote=3; footnote++; next
    }
    skip_footnote > 0 { skip_footnote--; next }
    /^file \[~\/rogue.save\]$/ {
        print "file [rogue53.save]";
        print "     By default, saves go to rogue53.save in the Windows";
        print "     user profile directory.  After a successful resume,";
        print "     the saved-game file is deleted.";
        in_file=1; file++; next
    }
    in_file {
        if ($0 == "") { in_file=0; print "" }
        next
    }
    /^          % rogue -s$/ {
        print "          .\\" exe " -s"; scores++; next
    }
    { print }
    END {
        if (named != 1 || resume != 1 || marker != 1 || opts != 1 ||
            footnote != 1 || scores != 1 || file != 1 || in_file || skip_footnote) {
            print "English guide: Windows substitution patterns did not all match." > "/dev/stderr"
            exit 1
        }
    }
' > "$out/rogue_en.txt"

# Keep the produced guides meaningful even if the upstream source changes.
for guide in "$out/rogue_ja.txt" "$out/rogue_en.txt"; do
    test -s "$guide"
    grep -Fq ".\\$exe -r" "$guide"
    grep -Fq ".\\$exe -s" "$guide"
done
