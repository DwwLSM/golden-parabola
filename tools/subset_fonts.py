#!/usr/bin/env python3
"""
Golden Parabola — Wired CJK + ASCII Font Subsetting & Verification Pipeline
Scans assets/i18n/*.json + assets/data/*.json to extract every unique Unicode codepoint
used by the game (plus printable ASCII & UI punctuation), subsets a SIL OFL .ttf/.otf
source font into assets/fonts/gp_ui_subset.ttf, and verifies 100% glyph coverage.

Usage:
    # Generate subset font from a SIL OFL source font:
    python tools/subset_fonts.py --font /path/to/LXGWWenKaiLite-Medium.ttf --out-font assets/fonts/gp_ui_subset.ttf

    # Audit & verify existing subset font covers 100% of i18n glyphs (used in CI):
    python tools/subset_fonts.py --verify-font assets/fonts/gp_ui_subset.ttf --out-chars build/glyph_charset.txt
"""

from __future__ import annotations

import argparse
import json
import pathlib
import struct
import sys


def collect_chars(paths: list[pathlib.Path]) -> set[str]:
    chars: set[str] = set(chr(c) for c in range(32, 127))  # Printable ASCII
    chars.update("—…·°×÷±「」『』《》【】（）！？，。、：；“”‘’¥$€£★☆♪♫↑↓←→简体繁體中文English")
    # Procedural 90s School chalkboard, motto banners, retro plaques & bulletin board calligraphy
    chars.update("高三（2）班距离高考天少壮不努力全力以赴二次函数黄金抛物线开口向下顶点入射角静音卫生值日表擦黑板扫教室倒垃圾评比一二三四五六组优秀课间涂鸦走廊禁止奔跑好好学习天天向上向前一小步文明一大步校园小卖部汽水酸梅汤冰棍零食男洗手间光荣榜公告模范奖通知上新课程表安全提示勤洗手蹲下起身互动")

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


def read_ttf_cmap_codepoints_pure(font_path: pathlib.Path) -> set[int]:
    """Zero-dependency pure-Python TTF cmap parser (formats 4 & 12) for CI verification."""
    data = font_path.read_bytes()
    if len(data) < 12:
        return set()
    num_tables = struct.unpack_from(">H", data, 4)[0]
    cmap_off = None
    for i in range(num_tables):
        off = 12 + i * 16
        tag = data[off : off + 4]
        if tag == b"cmap":
            cmap_off = struct.unpack_from(">I", data, off + 8)[0]
            break
    if cmap_off is None:
        return set()

    num_subtables = struct.unpack_from(">H", data, cmap_off + 2)[0]
    cps: set[int] = set()
    for i in range(num_subtables):
        sub_off = cmap_off + 4 + i * 8
        rel = struct.unpack_from(">I", data, sub_off + 4)[0]
        tbl = cmap_off + rel
        fmt = struct.unpack_from(">H", data, tbl)[0]
        if fmt == 4:
            seg_count = struct.unpack_from(">H", data, tbl + 6)[0] // 2
            end_off = tbl + 14
            start_off = end_off + seg_count * 2 + 2
            for s in range(seg_count):
                end_c = struct.unpack_from(">H", data, end_off + s * 2)[0]
                start_c = struct.unpack_from(">H", data, start_off + s * 2)[0]
                if start_c == 0xFFFF and end_c == 0xFFFF:
                    continue
                for cp in range(start_c, end_c + 1):
                    cps.add(cp)
        elif fmt == 12:
            num_groups = struct.unpack_from(">I", data, tbl + 12)[0]
            grp_off = tbl + 16
            for g in range(num_groups):
                start_c, end_c, _ = struct.unpack_from(">III", data, grp_off + g * 12)
                for cp in range(start_c, end_c + 1):
                    cps.add(cp)
    return cps


def subset_ttf(src_font: pathlib.Path, out_font: pathlib.Path, chars: set[str]) -> int:
    try:
        from fontTools import subset as ft_subset
        from fontTools.ttLib import TTFont
    except ImportError:
        print("[subset_fonts] Error: fontTools not installed. Run: pip install fonttools", file=sys.stderr)
        return 1

    out_font.parent.mkdir(parents=True, exist_ok=True)
    options = ft_subset.Options()
    options.layout_features = ["*"]
    options.hinting = False
    options.desubroutinize = True
    options.drop_tables += ["DSIG"]
    if out_font.suffix.lower() == ".woff2":
        options.flavor = "woff2"

    font = TTFont(str(src_font))
    subsetter = ft_subset.Subsetter(options=options)
    subsetter.populate(text="".join(sorted(chars)))
    subsetter.subset(font)
    font.save(str(out_font))
    font.close()

    orig_kb = src_font.stat().st_size / 1024.0
    sub_kb = out_font.stat().st_size / 1024.0
    print(f"[subset_fonts] Subset complete: {orig_kb:.1f} KB -> {sub_kb:.1f} KB ({out_font})")
    return 0


def main() -> int:
    parser = argparse.ArgumentParser(description="Subset and verify CJK+ASCII fonts for Golden Parabola.")
    parser.add_argument("--i18n-dir", type=pathlib.Path, default=pathlib.Path("assets/i18n"))
    parser.add_argument("--data-dir", type=pathlib.Path, default=pathlib.Path("assets/data"))
    parser.add_argument("--out-chars", type=pathlib.Path, default=pathlib.Path("build/glyph_charset.txt"))
    parser.add_argument("--font", type=pathlib.Path, default=None, help="Source SIL OFL .ttf/.otf font")
    parser.add_argument("--out-font", type=pathlib.Path, default=None, help="Output subset font (.ttf/.woff2)")
    parser.add_argument("--verify-font", type=pathlib.Path, default=None, help="Verify subset .ttf covers all glyphs")
    args = parser.parse_args()

    chars = collect_chars([args.i18n_dir, args.data_dir])
    sorted_text = "".join(sorted(chars))

    args.out_chars.parent.mkdir(parents=True, exist_ok=True)
    args.out_chars.write_text(sorted_text, encoding="utf-8")
    print(f"[subset_fonts] Collected {len(chars)} unique glyphs -> {args.out_chars}")

    if args.font and args.out_font:
        if not args.font.exists():
            print(f"[subset_fonts] Error: source font not found: {args.font}", file=sys.stderr)
            return 1
        rc = subset_ttf(args.font, args.out_font, chars)
        if rc != 0:
            return rc

    verify_target = args.verify_font or args.out_font
    if verify_target is not None:
        if not verify_target.exists():
            print(f"[subset_fonts] Error: font file missing: {verify_target}", file=sys.stderr)
            return 1
        cps = read_ttf_cmap_codepoints_pure(verify_target)
        missing = [ch for ch in sorted(chars) if ord(ch) != 32 and ord(ch) not in cps]
        size_kb = verify_target.stat().st_size / 1024.0
        print(f"[subset_fonts] Verified {verify_target} ({size_kb:.1f} KB): {len(cps)} cmap codepoints, {len(missing)} missing")
        if missing:
            print(f"[subset_fonts] MISSING GLYPHS: {''.join(missing[:60])}", file=sys.stderr)
            return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
