#!/usr/bin/env python3
"""Render the generated LVGL UI to PNG files without the controller board.

The images are a static preview of the EEZ-generated layout with demo zone
data. See simulator/README.md for the limitations.
"""

from __future__ import annotations

import argparse
import subprocess
import sys
from pathlib import Path

from PIL import Image


ROOT = Path(__file__).resolve().parent.parent
SIMULATOR = ROOT / "simulator"
BUILD = SIMULATOR / "build"

SCREENS = [
    ("01_main_program", "main", ["--tab", "0"]),
    ("02_main_quick_start", "main", ["--tab", "1"]),
    ("03_main_zone_times", "main", ["--tab", "2"]),
    ("04_main_settings_pause", "main", ["--tab", "3", "--subtab", "0"]),
    ("05_main_settings_screen", "main", ["--tab", "3", "--subtab", "1"]),
    ("06_main_settings_remote", "main", ["--tab", "3", "--subtab", "2"]),
    ("07_main_settings_feed", "main", ["--tab", "3", "--subtab", "3"]),
    ("08_main_settings_update", "main", ["--tab", "3", "--subtab", "4"]),
    ("09_main_settings_debug", "main", ["--tab", "3", "--subtab", "5"]),
    ("10_update_display", "update_display", []),
    ("11_update_selector", "update_selector", []),
    ("12_update_relay", "update_relay", []),
    ("13_log", "log", []),
    ("14_main_settings_instruction", "main", ["--tab", "3", "--subtab", "6"]),
    ("15_log_clear_confirm", "log", ["--clear-confirm"]),
    ("16_main_pumping", "main", ["--pumping"]),
    ("17_main_tank_empty", "main", ["--tank-empty"]),
    ("18_main_comm_error", "main", ["--comm-error"]),
    ("19_main_time_input", "main", ["--time-input"]),
    ("20_main_tank_pause", "main", ["--tank-pause"]),
    ("21_main_program_finished", "main", ["--program-finished"]),
    ("22_main_program_stopped", "main", ["--program-stopped"]),
]


def run(command: list[str], **kwargs) -> None:
    print("+", " ".join(command), flush=True)
    subprocess.run(command, check=True, **kwargs)


def build(no_build: bool) -> Path:
    exe = BUILD / "render_ui"
    if no_build:
        if not exe.exists():
            sys.exit("render_ui is not built; run without --no-build")
        return exe

    run([
        "cmake", "-S", str(SIMULATOR), "-B", str(BUILD),
        "-DCMAKE_BUILD_TYPE=Release",
    ], cwd=ROOT)
    run(["cmake", "--build", str(BUILD), "--target", "render_ui", "--parallel"], cwd=ROOT)
    return exe


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument(
        "--out", type=Path, default=SIMULATOR / "out",
        help="directory for PNG files (default: simulator/out)",
    )
    parser.add_argument("--no-build", action="store_true")
    args = parser.parse_args()

    exe = build(args.no_build)
    args.out.mkdir(parents=True, exist_ok=True)

    for name, screen, extra_args in SCREENS:
        ppm = BUILD / f"{name}.ppm"
        run([str(exe), screen, str(ppm), *extra_args], cwd=ROOT)
        with Image.open(ppm) as image:
            image.save(args.out / f"{name}.png")
        ppm.unlink()

    print(f"rendered {len(SCREENS)} images to {args.out}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
