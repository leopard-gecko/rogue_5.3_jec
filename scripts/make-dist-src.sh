#!/bin/sh
# Create the public Rogue 5.3 JEC source archive.
# A Git checkout uses the committed HEAD (the tagged commit in Actions).
# An unpacked source distribution is also supported, without Git metadata.
set -eu

if [ "$#" -ne 1 ]; then
    echo 'Usage: sh scripts/make-dist-src.sh RELEASE_NUMBER' >&2
    exit 1
fi
release_number=$1
case "$release_number" in
    ''|*[!0-9]*)
        echo 'The release number must contain digits only.' >&2
        exit 1
        ;;
esac

root_dir=$(CDPATH= cd "$(dirname "$0")/.." && pwd)
archive_base="rogue-5.3jec.${release_number}"
archive_file="$root_dir/${archive_base}-src.tar.gz"
stage_dir=$(mktemp -d "${TMPDIR:-/tmp}/rogue53-src.XXXXXX")
trap 'rm -rf "$stage_dir"' 0
trap 'exit 1' 1 2 3 15

if command -v git >/dev/null 2>&1 && \
   [ "$(git -C "$root_dir" rev-parse --show-toplevel 2>/dev/null || :)" = "$root_dir" ]; then
    # git archive excludes local builds, ignored files and uncommitted edits.
    git -C "$root_dir" archive --format=tar --prefix="${archive_base}/" HEAD > "$stage_dir/source.tar"
else
    # The same source tree can be repackaged after extracting a source ZIP.
    mkdir -p "$stage_dir/$archive_base"
    for item in .editorconfig .github .gitignore LICENSE Makefile \
                README.md README_en.md docs rogue.6.en.in rogue.6.ja.in \
                rogue_ja.txt src scripts homebrew; do
        if [ ! -e "$root_dir/$item" ]; then
            echo "Missing source-distribution item: $item" >&2
            exit 1
        fi
        cp -R "$root_dir/$item" "$stage_dir/$archive_base/"
    done
    rm -rf "$stage_dir/$archive_base/src/build"
    find "$stage_dir/$archive_base" -type f \( \
        -name '*.o' -o -name '*.exe' -o -name '*.scr' \
        -o -name '*.save' -o -name '*.save.tmp' \
        -o -name '*.zip' -o -name '.DS_Store' \
        -o -name 'rogue53' -o -name 'rogue53-wizard' \
        \) -exec rm -f {} +
    (cd "$stage_dir" && tar -cf "$stage_dir/source.tar" "$archive_base")
fi

gzip -n -c "$stage_dir/source.tar" > "$archive_file"
echo "Created: $(basename "$archive_file")"
