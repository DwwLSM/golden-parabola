#!/usr/bin/env python3
"""
Golden Parabola — CJK Font Subsetting Pipeline
Scans assets/i18n/*.json + assets/data/*.json to extract every unique Unicode codepoint
used by the game (plus printable ASCII) and invokes fonttools/pyftsubset when a source
OFL .ttf/.otf font is provided.

Usage:
    python tools/subset_fonts.py --i18n-dir assets/i18n --out-chars build/used_chars.txt
    python tools/subset_fonts.py --i18n-dir assets/i18n --font path/to/SourceHanSans.otf --out-font build/gp_subset.woff2
"""

from __future__ import annotations

import argparse
import json
import pathlib
import shutil
import subprocess
import sys


def collect_chars(paths: list[pathlib.Path]) -> set[str]:
    chars: set[str] = set(chr(c) for c in range(32, 127))  # Printable ASCII
    chars.update("—…·°×÷±「」『』《》【】（）！？，。、：；“”‘’¥$€£★☆♪♫↑↓←→")

    def walk(obj: object) -> None:
        if isinstance(obj, str):
            chars.update(ch for ch in obj if ord(ch) >= 32)
        elif isinstance(obj, list):
            for item in obj:
                walk(item)
        elif isinstance(obj, dict):
            for k, v in obj.items():
                walk(k)
                walk(v)

    for p in paths:
        if not p.exists():
            continue
        for json_file in sorted(p.rglob("*.json")):
            data = json.loads(json_file.read_text(encoding="utf-8"))
            walk(data)
    return chars


def main() -> int:
    parser = argparse.ArgumentParser(description="Subset CJK fonts from Golden Parabola localization files.")
    parser.add_argument("--i18n-dir", type=pathlib.Path, default=pathlib.Path("assets/i18n"))
    parser.add_argument("--data-dir", type=pathlib.Path, default=pathlib.Path("assets/data"))
    parser.add_argument("--out-chars", type=pathlib.Path, default=pathlib.Path("build/glyph_charset.txt"))
    parser.add_argument("--font", type=pathlib.Path, default=None, help="Optional SIL OFL .ttf/.otf source font")
    parser.add_argument("--out-font", type=pathlib.Path, default=None, help="Output subset font (.ttf/.woff2)")
    args = parser.parse_args()

    chars = collect_chars([args.i18n_dir, args.data_dir])
    sorted_text = "".join(sorted(chars))

    args.out_chars.parent.mkdir(parents=True, exist_ok=True)
    args.out_chars.write_text(sorted_text, encoding="utf-8")
    print(f"[subset_fonts] Collected {len(chars)} unique glyphs -> {args.out_chars}")

    if args.font and args.out_font:
        if not args.font.exists():
            print(f"[subset_fonts] Warning: source font not found: {args.font}", file=sys.stderr)
            return 0
        pyftsubset = shutil.which("pyftsubset")
        if not pyftsubset:
            print("[subset_fonts] Warning: fonttools (pyftsubset) not installed; skipping binary subset.", file=sys.stderr)
            return 0
        args.out_font.parent.mkdir(parents=True, exist_ok=True)
        cmd = [
            pyftsubset,
            str(args.font),
            f"--text-file={args.out_chars}",
            f"--output-file={args.out_font}",
            "--layout-features=*",
            "--no-hinting",
            "--desubroutinize",
        ]
        if args.out_font.suffix.lower() == ".woff2":
            cmd.append("--flavor=woff2")
        print(f"[subset_fonts] Running: {' '.join(cmd)}")
        res = subprocess.run(cmd, check=False)
        if res.returncode != 0:
            print(f"[subset_fonts] pyftsubset exited with {res.returncode}", file=sys.stderr)
            return res.returncode
        orig_kb = args.font.stat().st_size / 1024.0
        sub_kb = args.out_font.stat().st_size / 1024.0
        print(f"[subset_fonts] Subset complete: {orig_kb:.1f} KB -> {sub_kb:.1f} KB ({args.out_font})")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
