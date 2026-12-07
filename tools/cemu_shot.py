#!/usr/bin/env python3
"""Set CEMU_ROM (your own TI-84 Plus CE ROM dump) and optionally CEMU_EXE.

Launch CEmu with ROM + clibs.8xg + DESMOS.8xp, run autotest sequence, and capture final settled screenshot."""

import argparse
import os
import json
import subprocess
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
def resolve_rom() -> Path:
    candidates = [
        os.environ.get("CEMU_ROM", ""),
        os.environ.get("TI84CE_ROM", ""),
        str(ROOT / "tools" / "ti84ce.rom"),
    ]
    for c in candidates:
        if c and Path(c).is_file():
            return Path(c)
    return Path("")


ROM_PATH = resolve_rom()
CEMU_EXE = Path(os.environ.get("CEMU_EXE", r"C:\CEmu\CEmu.exe"))
CLIBS_8XG = ROOT / "tools" / "clibs.8xg"
DESMOS_8XP = ROOT / "bin" / "DESMOS.8xp"


def run_and_screenshot(seq: list[str], out_png: Path, delay_ms: int = 500) -> int:
    if not ROM_PATH or not ROM_PATH.is_file():
        print("ERROR: TI-84 Plus CE ROM not found. Set CEMU_ROM or TI84CE_ROM.")
        return 1
    out_png.parent.mkdir(parents=True, exist_ok=True)
    if out_png.exists():
        out_png.unlink()

    test_json = ROOT / "tests" / "_tmp_shot.json"
    cfg = {
        "rom": str(ROM_PATH),
        "transfer_files": [str(CLIBS_8XG), str(DESMOS_8XP)],
        "target": {"name": "DESMOS", "isASM": True},
        "delay_after_key": 70,
        "delay_after_step": 80,
        "sequence": ["delay|3000", "key|clear", "delay|500", "action|launch", "delay|600"] + seq + [f"delay|{delay_ms}", "delay|60000"],
        "hashes": {},
    }
    test_json.write_text(json.dumps(cfg, indent=2), encoding="utf-8")

    cemu_id = f"desmos_at_{int(time.time() * 1000) % 100000}"
    cmd = [
        str(CEMU_EXE),
        "--id", cemu_id,
        "--rom", str(ROM_PATH),
        "--no-state",
        "--no-settings",
        "--no-test-dialog",
        "--send-arch", str(CLIBS_8XG),
        "--send", str(DESMOS_8XP),
        "--auto-test", str(test_json.resolve()),
    ]
    proc = subprocess.Popen(cmd)
    try:
        # Initial boot + launch wait
        time.sleep(10.0)
        last_bytes = b""
        stable = 0
        for step_i in range(30):
            if out_png.exists():
                out_png.unlink()
            subprocess.run(
                [str(CEMU_EXE), "--id", cemu_id, "--screenshot", str(out_png.resolve())],
                check=False,
                timeout=10,
            )
            time.sleep(0.35)
            if out_png.is_file():
                cur = out_png.read_bytes()
                if len(cur) > 2200:
                    if cur == last_bytes:
                        stable += 1
                        if stable >= 2:
                            break
                    else:
                        stable = 0
                    last_bytes = cur
            time.sleep(0.75)
    finally:
        proc.terminate()
        try:
            proc.wait(timeout=3)
        except subprocess.TimeoutExpired:
            proc.kill()

    if out_png.is_file() and out_png.stat().st_size > 2000:
        print(f"Screenshot saved: {out_png} ({out_png.stat().st_size} bytes)")
        return 0
    sz = out_png.stat().st_size if out_png.is_file() else -1
    print(f"ERROR: screenshot did not reach Desmos UI: {out_png} ({sz} bytes)")
    return 1


if __name__ == "__main__":
    p = argparse.ArgumentParser()
    p.add_argument("--out", required=True)
    p.add_argument("--keys", nargs="*", default=[], help="Sequence steps like 'key|mode' or 'delay|300'")
    p.add_argument("--delay", type=int, default=600)
    args = p.parse_args()
    raise SystemExit(run_and_screenshot(args.keys, Path(args.out), delay_ms=args.delay))
