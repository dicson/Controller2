#!/usr/bin/env python3
"""Build, flash, and capture logs from the Controller2 test board."""

from __future__ import annotations

import argparse
import glob
import os
import shutil
import subprocess
import sys
import time
from pathlib import Path

import serial


ROOT = Path(__file__).resolve().parent.parent
DEFAULT_ENV = "esp32s3box"
DEFAULT_BAUD = 115200


def pio_executable() -> str:
    candidates = [
        os.environ.get("PIO"),
        shutil.which("pio"),
        str(Path.home() / ".platformio/penv/bin/pio"),
    ]
    for candidate in candidates:
        if candidate and Path(candidate).is_file():
            return candidate
    raise SystemExit("PlatformIO not found; set PIO or install PlatformIO Core")


def find_port(explicit: str | None) -> str:
    if explicit:
        return explicit
    if os.environ.get("CONTROLLER2_PORT"):
        return os.environ["CONTROLLER2_PORT"]

    candidates: list[str] = []
    for pattern in (
        "/dev/ttyUSB*",
        "/dev/ttyACM*",
        "/dev/serial/by-id/*",
    ):
        for path in glob.glob(pattern):
            resolved = str(Path(path).resolve())
            if resolved not in candidates:
                candidates.append(resolved)

    if not candidates:
        raise SystemExit(
            "Serial port not found. Connect the board and check /dev/ttyUSB* or "
            "/dev/ttyACM*. You can also set CONTROLLER2_PORT."
        )
    if len(candidates) > 1:
        raise SystemExit(
            "Several serial ports found; choose one with --port or CONTROLLER2_PORT:\n"
            + "\n".join(f"  {path}" for path in candidates)
        )
    return candidates[0]


def run(command: list[str]) -> int:
    print("+", " ".join(command), flush=True)
    return subprocess.run(command, cwd=ROOT, check=False).returncode


def build(args: argparse.Namespace) -> int:
    command = [pio_executable(), "run", "-e", args.env]
    return run(command)


def flash(args: argparse.Namespace) -> int:
    port = find_port(args.port)
    command = [
        pio_executable(),
        "run",
        "-e",
        args.env,
        "-t",
        "upload",
        "--upload-port",
        port,
    ]
    return run(command)


def capture(args: argparse.Namespace) -> int:
    port = find_port(args.port)
    output = None
    if args.output:
        output = Path(args.output)
        output.parent.mkdir(parents=True, exist_ok=True)
        output = output.open("wb")

    try:
        with serial.Serial(port, args.baud, timeout=0.2) as device:
            if not args.no_reset:
                # Same reset sequence that esptool uses for a normal boot.
                device.setDTR(False)  # GPIO0 high
                device.setRTS(True)   # EN low: reset
                time.sleep(0.15)
                device.setRTS(False)  # EN high: start

            print(f"capturing {port} at {args.baud} baud for {args.seconds} s", file=sys.stderr)
            deadline = time.monotonic() + args.seconds
            while time.monotonic() < deadline:
                data = device.read(4096)
                if not data:
                    continue
                if output:
                    output.write(data)
                    output.flush()
                sys.stdout.buffer.write(data)
                sys.stdout.buffer.flush()
    except serial.SerialException as error:
        print(f"serial error: {error}", file=sys.stderr)
        return 1
    except KeyboardInterrupt:
        pass
    finally:
        if output:
            output.close()
    return 0


def monitor(args: argparse.Namespace) -> int:
    if not sys.stdin.isatty() or not sys.stdout.isatty():
        print(
            "Interactive monitor needs a terminal. Use 'board.py log --seconds N' "
            "for a non-interactive capture.",
            file=sys.stderr,
        )
        return 2
    port = find_port(args.port)
    command = [
        pio_executable(),
        "device",
        "monitor",
        "--port",
        port,
        "--baud",
        str(args.baud),
    ]
    os.execv(command[0], command)
    return 1  # not reached


def show_port(args: argparse.Namespace) -> int:
    print(find_port(args.port))
    return 0


def add_port_argument(parser: argparse.ArgumentParser) -> None:
    parser.add_argument("--port", help="serial port (default: autodetect)")


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    subparsers = parser.add_subparsers(dest="command", required=True)

    build_parser = subparsers.add_parser("build", help="build the firmware")
    build_parser.add_argument("--env", default=DEFAULT_ENV)
    build_parser.set_defaults(handler=build)

    flash_parser = subparsers.add_parser("flash", help="build and upload the firmware")
    flash_parser.add_argument("--env", default=DEFAULT_ENV)
    add_port_argument(flash_parser)
    flash_parser.set_defaults(handler=flash)

    log_parser = subparsers.add_parser("log", help="reset and capture Serial output")
    add_port_argument(log_parser)
    log_parser.add_argument("--baud", type=int, default=DEFAULT_BAUD)
    log_parser.add_argument("--seconds", type=float, default=8)
    log_parser.add_argument("--output", help="also save the raw bytes to this file")
    log_parser.add_argument("--no-reset", action="store_true")
    log_parser.set_defaults(handler=capture)

    monitor_parser = subparsers.add_parser("monitor", help="open an interactive Serial monitor")
    add_port_argument(monitor_parser)
    monitor_parser.add_argument("--baud", type=int, default=DEFAULT_BAUD)
    monitor_parser.set_defaults(handler=monitor)

    port_parser = subparsers.add_parser("port", help="show the detected serial port")
    add_port_argument(port_parser)
    port_parser.set_defaults(handler=show_port)

    args = parser.parse_args()
    return args.handler(args)


if __name__ == "__main__":
    raise SystemExit(main())
