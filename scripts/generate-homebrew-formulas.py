#!/usr/bin/env python3
"""Build Homebrew Formula candidates using the exact Release source tar.gz.

These files are Actions artifacts only; do not publish them until the draft
Release is published. Preview/test builds do not represent published assets.
"""
import argparse
import hashlib
from pathlib import Path
import re

REPO = "leopard-gecko/rogue_5.3_jec"
FORMULAS = ("rogue53.rb", "rogue53-wizard.rb")
TEMPLATE_DIR = Path(__file__).resolve().parent.parent / "homebrew" / "templates"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--tag", required=True, help="Exact release tag, e.g. v001")
    parser.add_argument("--source", required=True, type=Path,
                        help="Exact tar.gz downloaded from this Actions run")
    parser.add_argument("--output-dir", required=True, type=Path)
    args = parser.parse_args()

    if not re.fullmatch(r"v[0-9]{3}", args.tag, flags=re.ASCII):
        parser.error("release tag must be v followed by exactly three digits")
    number = args.tag[1:]
    expected_name = f"rogue-5.3jec.{number}-src.tar.gz"
    if args.source.name != expected_name:
        parser.error(f"source archive must be {expected_name}, got {args.source.name}")
    if not args.source.is_file() or args.source.stat().st_size == 0:
        parser.error("source archive is missing or empty")

    sha = hashlib.sha256()
    with args.source.open("rb") as source:
        for chunk in iter(lambda: source.read(1024 * 1024), b""):
            sha.update(chunk)
    source_sha256 = sha.hexdigest()
    source_url = (f"https://github.com/{REPO}/releases/download/"
                  f"{args.tag}/{expected_name}")
    replacements = {
        "@SOURCE_URL@": source_url,
        "@VERSION@": f"5.3jec.{number}",
        "@SHA256@": source_sha256,
    }

    args.output_dir.mkdir(parents=True, exist_ok=True)
    for filename in FORMULAS:
        template_path = TEMPLATE_DIR / f"{filename}.in"
        template = template_path.read_text(encoding="utf-8")
        for placeholder, value in replacements.items():
            if template.count(placeholder) != 1:
                raise ValueError(f"{filename}: expected one {placeholder} placeholder")
            template = template.replace(placeholder, value)
        if re.search(r"@[A-Z_]+@", template):
            raise ValueError(f"{filename}: unresolved placeholder")
        output_file = args.output_dir / filename
        output_file.write_text(template, encoding="utf-8")
        print(f"Generated {output_file}")

    print(f"Source SHA-256: {source_sha256}")
    print(f"Source URL: {source_url}")
    print("Publish the draft Release before updating homebrew-game.")


if __name__ == "__main__":
    main()
