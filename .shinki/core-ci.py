"""Build a single target. CoreKit verifies the closure and stages release artifacts."""
import argparse
import hashlib
import json
import os
import shutil
import subprocess
import sys
import urllib.request
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SHINKI = Path(__file__).resolve().parent


def digest(path):
    value = hashlib.sha256()
    with open(path, "rb") as stream:
        for chunk in iter(lambda: stream.read(1 << 20), b""):
            value.update(chunk)
    return value.hexdigest()


def release_worker(target, archive):
    """Fetch the reviewed worker bundle published with the previous adapter revision."""
    pin = json.loads((SHINKI / "worker-inputs.json").read_bytes())
    record = pin["assets"][target]
    attribution = Path(os.environ.get("CORE_ATTRIBUTION", ""))
    if not attribution.is_absolute():
        attribution = ROOT / attribution
    allocation = json.loads(attribution.read_bytes())
    upstream = allocation["upstream_identity"]["commit"]
    if upstream != pin["upstream_commit"]:
        raise SystemExit("Worker bundle pin differs from the tracked upstream commit")
    if target == "wasm32-unknown-emscripten" and digest(ROOT / "web/adapter.js") != pin["adapter_web_sha256"]:
        raise SystemExit("Web adapter changed since the reviewed worker bundle; rebuild the Web worker")
    archive.parent.mkdir(parents=True, exist_ok=True)
    url = f"https://github.com/{pin['repo']}/releases/download/{record['release']}/{record['name']}"
    print(f"Downloading reviewed worker bundle {url}", flush=True)
    request = urllib.request.Request(url, headers={"User-Agent": "ShinkiEMU-core-ci"})
    with urllib.request.urlopen(request, timeout=300) as source, archive.open("wb") as sink:
        shutil.copyfileobj(source, sink)
    if digest(archive) != record["sha256"]:
        archive.unlink(missing_ok=True)
        raise SystemExit("Worker bundle digest differs from .shinki/worker-inputs.json")
    bundle = zipfile.ZipFile(archive)
    manifest = json.loads(bundle.read("core.json"))
    if manifest.get("identity", {}).get("upstream", {}).get("commit") != pin["upstream_commit"]:
        bundle.close()
        archive.unlink(missing_ok=True)
        raise SystemExit("Worker bundle manifest upstream differs from the tracked identity")
    return bundle


def safe_member(bundle, item, root):
    relative = Path(item.filename)
    if relative.is_absolute() or ".." in relative.parts:
        raise SystemExit(f"Unsafe worker bundle path: {item.filename}")
    destination = root / relative
    destination.parent.mkdir(parents=True, exist_ok=True)
    destination.write_bytes(bundle.read(item))
    return destination


parser = argparse.ArgumentParser()
parser.add_argument("--target", required=True, choices=[row["target"] for row in json.loads(Path(__file__).with_name("targets.json").read_bytes())])
parser.add_argument("--mode", required=True, choices=["standalone"])
parser.add_argument("--out", required=True, type=Path)
args = parser.parse_args()
args.out.mkdir(parents=True, exist_ok=True)
if args.target == "wasm32-unknown-emscripten":
    prefix = os.environ.get("SHINKI_AI5_WEB_PREFIX")
    if prefix:
        prefix = Path(prefix).resolve()
        kit = Path(os.environ["SHINKI_COREKIT_ROOT"]).resolve()
        subprocess.run([sys.executable, ".shinki/portable.py", "web", "--kit", kit,
                        "--prefix", prefix, "--extra-archive", prefix / "lib/libharfbuzz.a"],
                       cwd=ROOT, check=True)
    elif os.environ.get("CORE_ATTRIBUTION"):
        work = args.out.resolve() / "worker-inputs" / "web"
        work.mkdir(parents=True, exist_ok=True)
        archive = args.out.resolve() / "worker-web.zip"
        bundle = release_worker(args.target, archive)
        try:
            if bundle.read("adapter.js") != (ROOT / "web/adapter.js").read_bytes():
                raise SystemExit("Worker bundle adapter differs from the tracked Web adapter")
            out = ROOT / "web/out"
            out.mkdir(parents=True, exist_ok=True)
            (out / "core.js").write_bytes(bundle.read("bindings.js"))
            (out / "core_bg.wasm").write_bytes(bundle.read("shinki_emu_core.wasm"))
        finally:
            bundle.close()
            archive.unlink(missing_ok=True)
    else:
        raise SystemExit("Set SHINKI_AI5_WEB_PREFIX or a release attribution for Web")
    sys.path.insert(0, str(Path(os.environ["SHINKI_WEB_MANAGER"]) / "Platforms/Web"))
    from web import package_core
    package_core(ROOT, ROOT / "web/web.json", ROOT / "web/out", args.out, "https://localhost")
    shutil.copyfile(args.out / "v2/ai5-sdl2-web.zip", args.out / "core.zip")
    sys.exit(0)
if args.target == "x86_64-pc-windows-msvc" and os.environ.get("CORE_ATTRIBUTION") and not os.environ.get("SHINKI_AI5_WORKER"):
    work = args.out.resolve() / "worker-inputs" / "windows"
    work.mkdir(parents=True, exist_ok=True)
    archive = args.out.resolve() / "worker-windows.zip"
    bundle = release_worker(args.target, archive)
    try:
        prefix = "Resources/worker/"
        for item in bundle.infolist():
            if item.is_dir() or not item.filename.startswith(prefix):
                continue
            relative = item.filename[len(prefix):]
            if not relative or Path(relative).is_absolute() or ".." in Path(relative).parts:
                raise SystemExit(f"Unsafe worker bundle path: {item.filename}")
            target = work / relative
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(bundle.read(item))
        for required in ("ai5.exe", "fonts", "SDL2.dll", "SDL2_ttf.dll"):
            if not (work / required).exists():
                raise SystemExit(f"Worker bundle is missing {required}")
    finally:
        bundle.close()
        archive.unlink(missing_ok=True)
    os.environ["SHINKI_AI5_WORKER"] = str(work.resolve())
if args.target == "x86_64-unknown-linux-gnu" and os.environ.get("CORE_ATTRIBUTION") and not os.environ.get("SHINKI_AI5_LINUX_WORKER"):
    work = args.out.resolve() / "worker-inputs" / "linux"
    work.mkdir(parents=True, exist_ok=True)
    archive = args.out.resolve() / "worker-linux.zip"
    bundle = release_worker(args.target, archive)
    try:
        worker = work / "ai5"
        runtime = []
        licenses = []
        for item in bundle.infolist():
            if item.is_dir():
                continue
            name = item.filename
            if name == "Resources/ai5":
                worker.parent.mkdir(parents=True, exist_ok=True)
                worker.write_bytes(bundle.read(item))
                worker.chmod(0o755)
            elif "/" not in name and name not in ("core.json", "libshinki_emu_ai5_sdl2.so"):
                path = safe_member(bundle, item, work / "runtime")
                runtime.append(str(path.resolve()))
            elif name.startswith("licenses/linux/"):
                path = safe_member(bundle, item, work / "package")
                licenses.append({"source": str(path.resolve()), "dest": name})
        if not worker.is_file() or not runtime or not licenses:
            raise SystemExit("Unexpected ai5-sdl2 Linux worker bundle layout")
        descriptor = work / "native-inputs.json"
        descriptor.write_text(json.dumps({
            "runtime": sorted(runtime), "licenses": licenses,
            "package_files": [], "ndk_openmp": False,
        }, indent=2), encoding="utf8")
        os.environ["SHINKI_AI5_LINUX_WORKER"] = str(worker.resolve())
        os.environ["SHINKI_AI5_LINUX_INPUTS"] = str(descriptor.resolve())
    finally:
        bundle.close()
        archive.unlink(missing_ok=True)
if args.target == "x86_64-unknown-linux-gnu" and os.environ.get("GITHUB_ACTIONS") == "true" and not os.environ.get("SHINKI_AI5_LINUX_WORKER"):
    subprocess.run(["sudo", "apt-get", "install", "-y", "--no-install-recommends",
                    "meson", "libsdl2-dev", "libsdl2-ttf-dev", "libsndfile1-dev",
                    "libpng-dev", "libavcodec-dev", "libavformat-dev", "libavutil-dev",
                    "libswscale-dev"], check=True)
with (args.out / "cargo.jsonl").open("wb") as log:
    subprocess.run(["cargo", "build", "--locked", "--release", "--lib",
                    "--target", args.target, "--message-format=json-render-diagnostics"],
                   cwd=ROOT, stdout=log, check=True)
