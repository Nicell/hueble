#!/usr/bin/env python3
"""Deterministic install, control, and native screenshot capture for Hueble."""

from __future__ import annotations

import argparse
import os
import shutil
import subprocess
import time
from pathlib import Path
from uuid import UUID

from PIL import Image
from libpebble2.communication import PebbleConnection
from libpebble2.communication.transports.qemu.protocol import QemuButton
from libpebble2.services.appmessage import AppMessageService, Int32
from libpebble2.services.screenshot import Screenshot
from pebble_tool.commands.emucontrol import send_data_to_qemu
from pebble_tool.sdk import get_sdk_persist_dir
from pebble_tool.sdk.emulator import ManagedEmulatorTransport


APP_UUID = UUID("414b4d85-a237-48e1-8ea1-68327e4dd740")
PROJECT_ROOT = Path(__file__).resolve().parent.parent
DEFAULT_PLATFORM = "gabbro"
FRAME_SETTLE_SECONDS = 0.5


def pebble(*arguments: str) -> None:
    subprocess.run(["pebble", *arguments], cwd=PROJECT_ROOT, check=True)


def click(transport: ManagedEmulatorTransport, button: int, repeat: int = 1) -> None:
    for _ in range(repeat):
        send_data_to_qemu(transport, QemuButton(state=button))
        time.sleep(0.12)
        send_data_to_qemu(transport, QemuButton(state=0))
        time.sleep(FRAME_SETTLE_SECONDS)


def capture(connection: PebbleConnection, output: Path) -> None:
    time.sleep(FRAME_SETTLE_SECONDS)
    rows = Screenshot(connection).grab_image()
    height = len(rows)
    width = len(rows[0]) // 3
    pixels = b"".join(bytes(row) for row in rows)
    output.parent.mkdir(parents=True, exist_ok=True)
    Image.frombytes("RGB", (width, height), pixels).save(output)


def install(platform: str) -> None:
    os.environ["HUEBLE_SCREENSHOTS"] = "1"
    pebble("build")
    pebble("kill", "--force")
    shutil.rmtree(get_sdk_persist_dir(platform), ignore_errors=True)
    pebble("install", "--emulator", platform)
    time.sleep(0.8)


def store_gallery(platform: str, output: Path) -> None:
    install(platform)
    output = output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    for stale_screenshot in output.glob("*.png"):
        stale_screenshot.unlink()

    transport = ManagedEmulatorTransport(platform)
    connection = PebbleConnection(transport)
    connection.connect()
    connection.run_async()
    try:
        AppMessageService(connection).send_message(APP_UUID, {1: Int32(99)})
        started = time.monotonic()

        time.sleep(max(0, started + 0.65 - time.monotonic()))
        capture(connection, output / "05-connect.png")
        time.sleep(max(0, started + 5.3 - time.monotonic()))
        capture(connection, output / "01-light.png")

        click(transport, QemuButton.Button.Down)
        capture(connection, output / "02-scene.png")
        click(transport, QemuButton.Button.Select)
        capture(connection, output / "03-scenes.png")
        click(transport, QemuButton.Button.Back)
        click(transport, QemuButton.Button.Up, 2)
        click(transport, QemuButton.Button.Select)
        capture(connection, output / "04-rooms.png")
    finally:
        if transport.ws is not None:
            transport.ws.close()


def parser() -> argparse.ArgumentParser:
    result = argparse.ArgumentParser(description="Manage Hueble in Pebble QEMU.")
    result.add_argument("--platform", default=DEFAULT_PLATFORM,
                        choices=("gabbro", "emery"))
    subcommands = result.add_subparsers(dest="command", required=True)
    gallery = subcommands.add_parser(
        "store-gallery", help="Build, reset, and capture five store screenshots"
    )
    gallery.add_argument("output", type=Path)
    return result


def main() -> None:
    arguments = parser().parse_args()
    if arguments.command == "store-gallery":
        store_gallery(arguments.platform, arguments.output)


if __name__ == "__main__":
    main()
