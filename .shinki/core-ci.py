"""Build a single target. CoreKit verifies the closure and stages release artifacts."""
import argparse
import json
import shutil
import sys
import os
from pathlib import Path
import subprocess

parser = argparse.ArgumentParser()
parser.add_argument("--target", required=True, choices=[row["target"] for row in json.loads(Path(__file__).with_name("targets.json").read_bytes())])
parser.add_argument("--mode", required=True, choices=["standalone"])
parser.add_argument("--out", required=True, type=Path)
args = parser.parse_args()
if args.target == "wasm32-unknown-emscripten":
    prefix = Path(os.environ["SHINKI_AI5_WEB_PREFIX"]).resolve()
    kit = Path(os.environ["SHINKI_COREKIT_ROOT"]).resolve()
    root = Path(__file__).resolve().parents[1]
    subprocess.run([sys.executable, ".shinki/portable.py", "web", "--kit", kit,
                    "--prefix", prefix, "--extra-archive", prefix / "lib/libharfbuzz.a"],
                   cwd=root, check=True)
    sys.path.insert(0, str(Path(os.environ["SHINKI_WEB_MANAGER"]) / "Platforms/Web"))
    from web import package_core
    args.out.mkdir(parents=True, exist_ok=True)
    package_core(root, root / "web/web.json", root / "web/out", args.out, "https://localhost")
    shutil.copyfile(args.out / "v2/ai5-sdl2-web.zip", args.out / "core.zip")
    sys.exit(0)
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
