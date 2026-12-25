"""Build and check the native ABI owner. No release identity or upload."""
import argparse
import os
from pathlib import Path
import subprocess

parser = argparse.ArgumentParser()
parser.add_argument("--target", required=True, choices=["x86_64-pc-windows-msvc", "x86_64-unknown-linux-gnu"])
parser.add_argument("--mode", required=True, choices=["standalone"])
parser.add_argument("--out", required=True, type=Path)
args = parser.parse_args()
if args.target == "x86_64-unknown-linux-gnu" and os.environ.get("GITHUB_ACTIONS") == "true":
    subprocess.run(["sudo", "apt-get", "install", "-y", "--no-install-recommends",
                    "meson", "libsdl2-dev", "libsdl2-ttf-dev", "libsndfile1-dev",
                    "libpng-dev", "libavcodec-dev", "libavformat-dev", "libavutil-dev",
                    "libswscale-dev"], check=True)
args.out.mkdir(parents=True, exist_ok=True)
with (args.out / "cargo.jsonl").open("wb") as log:
    subprocess.run(["cargo", "build", "--locked", "--release", "--lib",
                    "--target", args.target, "--message-format=json-render-diagnostics"],
                   cwd=Path(__file__).resolve().parents[1], stdout=log, check=True)
