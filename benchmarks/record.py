#!/usr/bin/env python3
"""Simple benchmark archiver & history table generator for ce2026-FinalProject.

Usage:
  # Run benchmarks, archive raw logs under benchmarks/runs/<tag>/, and update HISTORY.md
  python3 benchmarks/record.py run --tag 02-m2-streaming --project ml-dsa --platform stm32 --note "2-poly streaming"
  python3 benchmarks/record.py run --tag 02-m2-qemu      --project all    --platform qemu

  # Regenerate benchmarks/HISTORY.md from all archived runs
  python3 benchmarks/record.py summary
"""

from __future__ import annotations

import argparse
import datetime as dt
import json
import re
import subprocess
import sys
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BENCH_DIR = ROOT / "benchmarks"
RUNS_DIR = BENCH_DIR / "runs"
HISTORY_MD = BENCH_DIR / "HISTORY.md"


def git_short_rev() -> str:
    try:
        out = subprocess.check_output(
            ["git", "rev-parse", "--short", "HEAD"], cwd=ROOT, text=True
        ).strip()
        dirty = subprocess.check_output(
            ["git", "status", "--porcelain", "--untracked-files=no"], cwd=ROOT, text=True
        ).strip()
        return f"{out}-dirty" if dirty else out
    except Exception:
        return "unknown"


def capture_stm32(bin_path: Path, port: str, baud: int, timeout: int) -> str:
    try:
        import serial  # type: ignore
    except ImportError:
        sys.exit("pyserial is required for --platform stm32 (pip install pyserial)")

    subprocess.run(
        ["st-flash", "write", str(bin_path), "0x8000000"], check=True
    )

    buf = ""
    for attempt in range(2):
        ser = serial.Serial(port, baud, timeout=0.5)
        ser.reset_input_buffer()
        time.sleep(0.1)
        subprocess.run(["st-flash", "reset"], check=True, capture_output=True)

        buf = ""
        t0 = time.time()
        while time.time() - t0 < timeout:
            data = ser.read(4096)
            if data:
                chunk = data.decode("utf-8", errors="replace")
                buf += chunk
                sys.stdout.write(chunk)
                sys.stdout.flush()
                if "*** ALL GOOD ***" in buf or "*** TEST FAILED ***" in buf:
                    time.sleep(0.3)
                    extra = ser.read(4096)
                    if extra:
                        chunk = extra.decode("utf-8", errors="replace")
                        buf += chunk
                        sys.stdout.write(chunk)
                    break
        ser.close()
        if "*** ALL GOOD ***" in buf or "*** TEST FAILED ***" in buf:
            break
        if attempt == 0:
            print("\n[WARN] Retrying reset/capture on serial port...", file=sys.stderr)

    # Strip any pre-reset output or leading reset glitch before the clean Test 1 banner
    idx = buf.rfind("=== Test 1:")
    if idx < 0:
        idx = buf.find("=== ")
    if idx > 0:
        buf = buf[idx:]
    if "*** ALL GOOD ***" not in buf:
        print("\n[WARN] '*** ALL GOOD ***' not seen in serial output.", file=sys.stderr)
    return buf


def run_project(project: str, run_dir: Path, platform: str, port: str, baud: int, timeout: int) -> None:
    proj_dir = ROOT / project
    print(f"\n=== Building {project} ({platform}) ===")
    subprocess.run(["make", "clean"], cwd=proj_dir, check=True)
    subprocess.run(["make", f"PLATFORM={platform}"], cwd=proj_dir, check=True)

    size_out = subprocess.check_output(
        ["make", "size", f"PLATFORM={platform}"], cwd=proj_dir, text=True
    )
    (run_dir / f"{project}-size.log").write_text(size_out, encoding="utf-8")

    if platform == "qemu":
        print(f"=== Running {project} on QEMU ===")
        run_out = subprocess.check_output(
            ["make", "run-qemu", f"PLATFORM=qemu"], cwd=proj_dir, text=True
        )
        print(run_out)
        (run_dir / f"{project}-qemu.log").write_text(run_out, encoding="utf-8")
    else:
        print(f"=== Flashing & capturing {project} on STM32 ({port} @ {baud}) ===")
        candidates = [
            proj_dir / "bin" / "stm32f4discovery.bin",
            proj_dir / "bin" / "stm32f407.bin",
        ]
        bin_path = next((p for p in candidates if p.exists()), candidates[0])
        run_out = capture_stm32(bin_path, port, baud, timeout)
        (run_dir / f"{project}-stm32.log").write_text(run_out, encoding="utf-8")


def _rx_int(text: str, pattern: str) -> int | None:
    m = re.search(pattern, text, re.MULTILINE)
    return int(m.group(1)) if m else None


def parse_size_log(path: Path) -> dict[str, int]:
    if not path.exists():
        return {}
    text = path.read_text(encoding="utf-8", errors="replace")
    total_text = total_bss = test_text = keccak_text = fips_text = ntt_text = poly_asm_text = 0
    for line in text.splitlines():
        m = re.match(r"^\s*(\d+)\s+(\d+)\s+(\d+)\s+\d+\s+[0-9a-fA-F]+\s+(\S+)", line)
        if not m:
            continue
        t, _d, b, name = int(m.group(1)), int(m.group(2)), int(m.group(3)), m.group(4)
        if name == "(TOTALS)":
            total_text, total_bss = t, b
        elif name.endswith("test.c.o"):
            test_text = t
        elif name.endswith("keccakf1600.S.o"):
            keccak_text = t
        elif name.endswith("fips202.c.o"):
            fips_text = t
        elif name.endswith("ntt_asm.S.o"):
            ntt_text = t
        elif name.endswith("poly_asm.S.o"):
            poly_asm_text = t
    return {
        "total_text": total_text,
        "impl_text": max(0, total_text - test_text),
        "total_bss": total_bss,
        "keccak_text": keccak_text,
        "fips_text": fips_text,
        "ntt_text": ntt_text,
        "poly_asm_text": poly_asm_text,
    }


def parse_mldsa_log(path: Path) -> dict[str, int | bool | None]:
    if not path.exists():
        return {}
    t = path.read_text(encoding="utf-8", errors="replace")
    return {
        "ok": "*** ALL GOOD ***" in t,
        "kp_cyc": _rx_int(t, r"cycles for keypair generation:\s*\n\s*(\d+)"),
        "sign_cyc": _rx_int(t, r"cycles for signature generation:\s*\n\s*(\d+)"),
        "sign_det10": _rx_int(t, r"cycles for sign deterministic avg10:\s*\n?\s*(\d+)"),
        "ver_cyc": _rx_int(t, r"cycles for signature verification:\s*\n\s*(\d+)"),
        "kp_stk": _rx_int(t, r"stack usage for keypair generation:\s*(\d+)\s*bytes"),
        "sign_stk": _rx_int(t, r"stack usage for signature generation:\s*(\d+)\s*bytes"),
        "ver_stk": _rx_int(t, r"stack usage for signature verification:\s*(\d+)\s*bytes"),
        "ntt_c": _rx_int(t, r"cycles for ntt \(C ref\):\s*\n\s*(\d+)"),
        "ntt_asm": _rx_int(t, r"cycles for ntt \(ASM\):\s*\n\s*(\d+)"),
        "inv_c": _rx_int(t, r"cycles for invntt_tomont \(C ref\):\s*\n\s*(\d+)"),
        "inv_asm": _rx_int(t, r"cycles for invntt_tomont \(ASM\):\s*\n\s*(\d+)"),
        "pw_c": _rx_int(t, r"cycles for poly_pointwise_montgomery \(C ref\):\s*\n\s*(\d+)"),
        "pw_asm": _rx_int(t, r"cycles for poly_pointwise_montgomery \(ASM\):\s*\n\s*(\d+)"),
        "red_c": _rx_int(t, r"cycles for poly_reduce \(C ref\):\s*\n\s*(\d+)"),
        "red_asm": _rx_int(t, r"cycles for poly_reduce \(ASM\):\s*\n\s*(\d+)"),
    }


def parse_shake_log(path: Path) -> dict[str, int | float | bool | None]:
    if not path.exists():
        return {}
    t = path.read_text(encoding="utf-8", errors="replace")
    loop_ov = _rx_int(t, r"empty loop x1024:\s*\n\s*(\d+)") or 0
    c_1024 = _rx_int(t, r"C reference perm x1024:\s*\n\s*(\d+)")
    asm_1024 = _rx_int(t, r"assembly perm x1024:\s*\n\s*(\d+)")
    # Note: shake256/test.c executes 2 permutations per iteration x 1024 = 2048 calls
    c_avg = round((c_1024 - loop_ov) / 2048) if c_1024 else None
    asm_avg = round((asm_1024 - loop_ov) / 2048) if asm_1024 else None
    return {
        "ok": "*** ALL GOOD ***" in t,
        "shake_cyc": _rx_int(t, r"cycles for SHAKE256:\s*\n\s*(\d+)"),
        "keccak_single": _rx_int(t, r"cycles for KeccakF1600:\s*\n\s*(\d+)"),
        "keccak_c_avg": c_avg,
        "keccak_asm_avg": asm_avg,
        "shake_stk": _rx_int(t, r"stack usage for SHAKE256:\s*(\d+)\s*bytes"),
        "keccak_stk": _rx_int(t, r"stack usage for KeccakF1600:\s*(\d+)\s*bytes"),
    }


def fmt_int(v: int | None) -> str:
    return f"{v:,}".replace(",", " ") if v is not None else "—"


def fmt_delta(v: int | None, base: int | None) -> str:
    if v is None or base is None or base == 0 or v == base:
        return ""
    pct = (v - base) / base * 100.0
    sign = "+" if pct > 0 else ""
    return f" ({sign}{pct:.1f}%)"


def fmt_speedup(c_val: int | None, asm_val: int | None) -> str:
    if not c_val or not asm_val:
        return "—"
    return f"**{c_val / asm_val:.2f}×**"


def generate_summary() -> None:
    run_dirs = sorted(p for p in RUNS_DIR.iterdir() if p.is_dir()) if RUNS_DIR.exists() else []

    lines: list[str] = [
        "# Benchmark History",
        "",
        "Auto-generated by `python3 benchmarks/record.py summary` from `benchmarks/runs/*/`.",
        "",
        "## Archived Runs",
        "",
        "| Run | Date | Commit | Platform | Notes |",
        "|---|---|---|---|---|",
    ]

    mldsa_rows = []
    mldsa_micro_rows = []
    shake_rows = []

    for rdir in run_dirs:
        meta_path = rdir / "meta.json"
        meta = json.loads(meta_path.read_text(encoding="utf-8")) if meta_path.exists() else {}
        tag = meta.get("tag", rdir.name)
        date = meta.get("date", "—")
        commit = meta.get("commit", "—")
        plat = meta.get("platform", "stm32" if any(rdir.glob("*-stm32.log")) else "qemu")
        note = meta.get("note", "")
        lines.append(f"| `{tag}` | {date} | `{commit}` | {plat} | {note} |")

        ml_log = rdir / "ml-dsa-stm32.log"
        if not ml_log.exists():
            ml_log = rdir / "ml-dsa-qemu.log"
        if ml_log.exists():
            ml = parse_mldsa_log(ml_log)
            sz = parse_size_log(rdir / "ml-dsa-size.log")
            mldsa_rows.append((tag, ml, sz))
            if ml.get("ntt_asm"):
                mldsa_micro_rows.append((tag, ml, sz))

        sh_log = rdir / "shake256-stm32.log"
        if not sh_log.exists():
            sh_log = rdir / "shake256-qemu.log"
        if sh_log.exists():
            sh = parse_shake_log(sh_log)
            sz = parse_size_log(rdir / "shake256-size.log")
            shake_rows.append((tag, sh, sz))

    if mldsa_rows:
        base_ml = mldsa_rows[0][1]
        base_det10 = next((ml.get("sign_det10") for _t, ml, _s in mldsa_rows if ml.get("sign_det10")), None)
        lines += [
            "",
            "## Part B — ML-DSA-65 End-to-End (Cycles, Stack & Code Size)",
            "",
            "| Run | `keypair` cyc. | `sign` cyc. | `sign` (det×10) | `verify` cyc. | `keypair` stack | `sign` stack | `verify` stack | Impl `.text` | `.bss` |",
            "|---|---:|---:|---:|---:|---:|---:|---:|---:|---:|",
        ]
        for idx, (tag, ml, sz) in enumerate(mldsa_rows):
            ref = base_ml if idx > 0 else {}
            det10_ref = base_det10 if (ml.get("sign_det10") and ml.get("sign_det10") != base_det10) else None
            lines.append(
                f"| `{tag}` "
                f"| {fmt_int(ml.get('kp_cyc'))}{fmt_delta(ml.get('kp_cyc'), ref.get('kp_cyc'))} "
                f"| {fmt_int(ml.get('sign_cyc'))}{fmt_delta(ml.get('sign_cyc'), ref.get('sign_cyc'))} "
                f"| {fmt_int(ml.get('sign_det10'))}{fmt_delta(ml.get('sign_det10'), det10_ref)} "
                f"| {fmt_int(ml.get('ver_cyc'))}{fmt_delta(ml.get('ver_cyc'), ref.get('ver_cyc'))} "
                f"| {fmt_int(ml.get('kp_stk'))} B{fmt_delta(ml.get('kp_stk'), ref.get('kp_stk'))} "
                f"| {fmt_int(ml.get('sign_stk'))} B{fmt_delta(ml.get('sign_stk'), ref.get('sign_stk'))} "
                f"| {fmt_int(ml.get('ver_stk'))} B{fmt_delta(ml.get('ver_stk'), ref.get('ver_stk'))} "
                f"| {fmt_int(sz.get('impl_text'))} B "
                f"| {fmt_int(sz.get('total_bss'))} B |"
            )

    if mldsa_micro_rows:
        lines += [
            "",
            "## Part B — ML-DSA-65 ASM vs C Microbenchmarks (Cycles)",
            "",
            "| Run | `ntt` (C → ASM) | `invntt` (C → ASM) | `pointwise` (C → ASM) | `reduce` (C → ASM) |",
            "|---|---|---|---|---|",
        ]
        for tag, ml, _sz in mldsa_micro_rows:
            lines.append(
                f"| `{tag}` "
                f"| {fmt_int(ml.get('ntt_c'))} → **{fmt_int(ml.get('ntt_asm'))}** ({fmt_speedup(ml.get('ntt_c'), ml.get('ntt_asm'))}) "
                f"| {fmt_int(ml.get('inv_c'))} → **{fmt_int(ml.get('inv_asm'))}** ({fmt_speedup(ml.get('inv_c'), ml.get('inv_asm'))}) "
                f"| {fmt_int(ml.get('pw_c'))} → **{fmt_int(ml.get('pw_asm'))}** ({fmt_speedup(ml.get('pw_c'), ml.get('pw_asm'))}) "
                f"| {fmt_int(ml.get('red_c'))} → **{fmt_int(ml.get('red_asm'))}** ({fmt_speedup(ml.get('red_c'), ml.get('red_asm'))}) |"
            )

    if shake_rows:
        base_sh = shake_rows[0][1]
        lines += [
            "",
            "## Part A — SHAKE256 (Cycles, Stack & Code Size)",
            "",
            "| Run | `KeccakF1600` (C → ASM) | `SHAKE256` (1 KiB) | `keccakf1600.S.o` | Stack (Perm / XOF) |",
            "|---|---:|---:|---:|---:|",
        ]
        for idx, (tag, sh, sz) in enumerate(shake_rows):
            ref = base_sh if idx > 0 else {}
            lines.append(
                f"| `{tag}` "
                f"| {fmt_int(sh.get('keccak_c_avg'))} → **{fmt_int(sh.get('keccak_asm_avg'))}** ({fmt_speedup(sh.get('keccak_c_avg'), sh.get('keccak_asm_avg'))}){fmt_delta(sh.get('keccak_asm_avg'), ref.get('keccak_asm_avg'))} "
                f"| {fmt_int(sh.get('shake_cyc'))}{fmt_delta(sh.get('shake_cyc'), ref.get('shake_cyc'))} "
                f"| {fmt_int(sz.get('keccak_text'))} B "
                f"| {fmt_int(sh.get('keccak_stk'))} B / {fmt_int(sh.get('shake_stk'))} B |"
            )

    lines.append("")
    HISTORY_MD.write_text("\n".join(lines), encoding="utf-8")
    print(f"Updated {HISTORY_MD.relative_to(ROOT)} ({len(run_dirs)} run(s)).")


def main() -> None:
    p = argparse.ArgumentParser(description="Archive CE2026 benchmarks and generate HISTORY.md")
    sub = p.add_subparsers(dest="cmd", required=True)

    p_run = sub.add_parser("run", help="Build, run, archive logs, and update HISTORY.md")
    p_run.add_argument("--tag", required=True, help="Run folder name (e.g. 02-m2-streaming)")
    p_run.add_argument("--project", choices=["ml-dsa", "shake256", "all"], default="ml-dsa")
    p_run.add_argument("--platform", choices=["stm32", "qemu"], default="stm32")
    p_run.add_argument("--port", default="/dev/ttyUSB0")
    p_run.add_argument("--baud", type=int, default=115200)
    p_run.add_argument("--timeout", type=int, default=120)
    p_run.add_argument("--note", default="", help="Short description of changes in this run")

    sub.add_parser("summary", help="Regenerate benchmarks/HISTORY.md from archived runs")

    args = p.parse_args()
    if args.cmd == "summary":
        generate_summary()
        return

    run_dir = RUNS_DIR / args.tag
    run_dir.mkdir(parents=True, exist_ok=True)
    projects = ["shake256", "ml-dsa"] if args.project == "all" else [args.project]
    for proj in projects:
        run_project(proj, run_dir, args.platform, args.port, args.baud, args.timeout)

    meta = {
        "tag": args.tag,
        "date": dt.date.today().isoformat(),
        "commit": git_short_rev(),
        "platform": args.platform,
        "note": args.note,
    }
    (run_dir / "meta.json").write_text(json.dumps(meta, indent=2) + "\n", encoding="utf-8")
    generate_summary()


if __name__ == "__main__":
    main()
