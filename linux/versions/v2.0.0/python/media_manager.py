#!/usr/bin/env python3
"""
Portable media folder scanner and shuffle manager for Live Wallpaper Widgets.
Can be used standalone via CLI or imported by the companion UI/scheduler.
"""

from __future__ import annotations

import argparse
import json
import random
from pathlib import Path

IMAGE_EXTS = {".png", ".jpg", ".jpeg", ".webp", ".bmp", ".gif"}
VIDEO_EXTS = {".mp4", ".mkv", ".webm", ".mov", ".avi", ".m4v"}


def scan_media_folder(folder: Path, recursive: bool = True) -> list[dict[str, str]]:
    if not folder.exists() or not folder.is_dir():
        return []

    iterator = folder.rglob("*") if recursive else folder.iterdir()
    items: list[dict[str, str]] = []
    for entry in iterator:
        if not entry.is_file():
            continue
        ext = entry.suffix.lower()
        if ext in IMAGE_EXTS:
            items.append({"path": str(entry.resolve()), "type": "image"})
        elif ext in VIDEO_EXTS:
            items.append({"path": str(entry.resolve()), "type": "video"})
    return sorted(items, key=lambda x: x["path"])


def main() -> None:
    parser = argparse.ArgumentParser(description="Scan and shuffle wallpaper media folder")
    parser.add_argument("folder", type=Path, help="Folder containing images/videos")
    parser.add_argument("--no-recursive", action="store_true", help="Only scan top-level folder")
    parser.add_argument("--shuffle", action="store_true", help="Shuffle output playlist")
    args = parser.parse_args()

    items = scan_media_folder(args.folder.expanduser(), recursive=not args.no_recursive)
    if args.shuffle:
        random.shuffle(items)
    print(json.dumps(items, indent=2))


if __name__ == "__main__":
    main()
