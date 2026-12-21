#!/usr/bin/env python3
import argparse
import hashlib
from pathlib import Path
import zipfile

ROOT = Path(__file__).resolve().parents[1]
ADDON = ROOT / "addons" / "hegel"

LIBRARIES = {
    "macos": ["libhegel.dylib"],
    "linux": ["libhegel.so"],
    "windows": ["hegel.dll"],
}


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--platform", choices=sorted(LIBRARIES), required=True)
    parser.add_argument("--architecture", required=True)
    parser.add_argument("--output", type=Path, required=True)
    args = parser.parse_args()

    files = [
        ADDON / "hegel.gdextension",
        ADDON / "hegel_runner.gd",
        ADDON / "hegel_test_runner.gd",
        ADDON / "hegel_scene_suite.gd",
        ADDON / "hegel_stack.gd",
    ]
    files.extend(sorted(ADDON.glob("*.uid")))
    files.extend(ADDON / "bin" / name for name in LIBRARIES[args.platform])
    for file in files:
        if not file.is_file():
            raise SystemExit(f"Required package file is missing: {file}")

    args.output.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(args.output, "w", zipfile.ZIP_DEFLATED) as archive:
        for file in files:
            archive.write(file, file.relative_to(ROOT))
        archive.write(ROOT / "README.md", "README.md")
        archive.write(ROOT / "LICENSE", "LICENSE")
    digest = hashlib.sha256(args.output.read_bytes()).hexdigest()
    checksum = args.output.with_suffix(args.output.suffix + ".sha256")
    checksum.write_text(f"{digest}  {args.output.name}\n")
    print(f"Created {args.output}")
    print(f"Created {checksum}")


if __name__ == "__main__":
    main()
