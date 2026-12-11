#!/usr/bin/env python3

import argparse
import re
import sys
from pathlib import Path

MIN_POINTS = 10
SPLIT = re.compile(r"[,;\s]+")

def read_text(path: Path) -> str:
    raw = path.read_bytes()
    for enc in ("utf-8-sig", "cp950", "latin-1"):
        try:
            return raw.decode(enc)
        except UnicodeDecodeError:
            continue
    raise ValueError("無法判斷文字編碼")

def is_number(token: str) -> bool:
    try:
        float(token)
        return True
    except ValueError:
        return False

def parse(text: str):
    lines = text.splitlines()
    meta = {}
    start = 0
    for i, line in enumerate(lines):
        s = line.strip()
        if s.lower() == "[data]":
            start = i + 1
        m = re.match(r"(Anode|Alpha1|Date)\s*=\s*(.+)", s)
        if m and m.group(1) not in meta:
            meta[m.group(1)] = m.group(2).strip()

    points = []
    for line in lines[start:]:
        tokens = [t for t in SPLIT.split(line.strip()) if t]
        if len(tokens) >= 2 and is_number(tokens[0]) and is_number(tokens[1]):
            points.append((tokens[0], tokens[1]))
    return points, meta

def check(points):
    warnings = []
    x = [float(p[0]) for p in points]
    steps = [b - a for a, b in zip(x, x[1:])]
    if any(s <= 0 for s in steps):
        warnings.append("2θ 不是嚴格遞增，請檢查原始檔")
    elif max(steps) > 1.5 * min(steps):
        warnings.append("步距不固定（最小 %.4f、最大 %.4f）" % (min(steps), max(steps)))
    if any(float(p[1]) < 0 for p in points):
        warnings.append("含有負的強度值")
    return warnings

def collect(inputs):
    files = []
    for item in inputs:
        p = Path(item)
        if p.is_dir():
            files.extend(sorted(p.glob("*.txt")))
        elif p.is_file():
            files.append(p)
        else:
            print(f"找不到：{item}", file=sys.stderr)
    return files

def main() -> int:
    ap = argparse.ArgumentParser(
        description="把 XRD 匯出的 txt 轉成 QualX 可匯入的雙欄 .dat / .xy")
    ap.add_argument("inputs", nargs="+", help="txt 檔或含有 txt 的資料夾")
    ap.add_argument("-e", "--ext", choices=["dat", "xy"], default="dat",
                    help="輸出副檔名（預設 dat）")
    ap.add_argument("-o", "--outdir", help="輸出資料夾（預設與原始檔相同）")
    ap.add_argument("-f", "--force", action="store_true",
                    help="覆蓋已存在的輸出檔")
    args = ap.parse_args()

    files = collect(args.inputs)
    if not files:
        print("沒有可轉換的 txt 檔。", file=sys.stderr)
        return 1

    outdir = Path(args.outdir) if args.outdir else None
    if outdir:
        outdir.mkdir(parents=True, exist_ok=True)

    done = skipped = failed = 0
    for src in files:
        dst = (outdir or src.parent) / (src.stem + "." + args.ext)
        if dst.exists() and not args.force:
            print(f"[略過] {dst.name} 已存在（加 -f 可覆蓋）")
            skipped += 1
            continue
        try:
            points, meta = parse(read_text(src))
            if len(points) < MIN_POINTS:
                raise ValueError(f"只找到 {len(points)} 個資料點，不像是圖譜檔")
        except (OSError, ValueError) as err:
            print(f"[失敗] {src.name}：{err}", file=sys.stderr)
            failed += 1
            continue

        dst.write_text("".join(f"{a} {b}\n" for a, b in points), encoding="ascii")
        done += 1

        info = f"{len(points)} 點，2θ {points[0][0]}–{points[-1][0]}°"
        if "Anode" in meta:
            info += f"，靶材 {meta['Anode']}"
        if "Alpha1" in meta:
            info += f"，Kα1 {meta['Alpha1']} Å"
        print(f"[完成] {src.name} → {dst.name}（{info}）")
        for w in check(points):
            print(f"       注意：{w}")

    print(f"\n轉換 {done} 個、略過 {skipped} 個、失敗 {failed} 個。")
    return 1 if failed else 0

if __name__ == "__main__":
    sys.exit(main())
