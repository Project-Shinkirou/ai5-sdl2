# AI5-SDL2 local producer candidate

The adapter lives here. Normal Meson builds still target the original player.
Keep the submodule revisions in the superproject. Use shinki_emu.h and shinki_cpu_bytes.hpp
from Project-Shinkirou/ShinkiEMU-CoreKit 35f7db403eb294afccc65f199e60c99a5656f984
under .local/Source/FamilyApi/shinki-emu-abi/include, with the published
Manager 0.7.0 pin e1de471b7ae6c54a6c1e7fe1b9f1f27cec92d922 under
.local/release/Source/FamilyApi/shinki-emu-abi/include for check.c.
Both use ABI 4, 53484b4900040002. These are local developer builds.

## CoreKit candidate CI

Pull requests to `shinki` run the read-only Windows x64 ABI check.
CoreKit `75a344142dff795d7978b09b820eb8bed7922f78` runs the locked
Rust producer and resolves the DLL and license closure. It does not stage,
upload or publish a package. The build-only Cargo version does not reserve
a release sequence. The standalone DLL needs the separate game worker.

For a local check, initialize submodules recursively and place that CoreKit
checkout at `../corekit`. Use a Visual Studio x64 developer prompt with CMake,
Ninja, Rust and Python 3.11 or later.

```sh
python .shinki/core-ci.py --target x86_64-pc-windows-msvc --mode standalone --out ../core-build-input
```

The manual Linux check also compiles the Meson worker with FFmpeg, libsndfile,
SDL2 and SDL2_ttf. This checks compilation and the shared ABI owner.
Executable placement, the worker runtime closure, font licensing and game
acceptance remain separate release requirements.

## Integration

Manager 0.8.1 recognizes ai5win. Producer registration and catalog approval
are still separate. An unmodified 0.7.0
headless invocation calls detect_game_directory and filters known families
before loading a library. Empty directory returns SHINKI_EMU_GAME_ENGINE_UNRECOGNIZED.
Do not use AI6WIN as an alias. Its probe requires a 0x110-byte ARC index
stride with big endian sizes and offsets. Here the worker uses libai5,
engine-specific INI title selection, MES startup and per-title dispatch.
The producer requires an upstream entry INI plus mes.arc, data.arc or start.mes.
It checks the CP932 CONFIG TITLE against entries extracted from upstream
and filtered by the README compatibility table. Custom archive names may
need stronger metadata. AIWIN.INI alone is ambiguous and not sufficient.

The native ABI owner launches a private copy of the original player as a
child, avoiding process-global chdir, exit, VM state and SDL state in Manager.
A first open copies regular files into a per-source private data directory.
No symlinks are followed in that copy. The original save routines run there.
The private copy takes disk space and does not refresh when source files
change. Use trusted local installations only. This is not a security sandbox.
Headers, extension tables and immutable CPU leases belong to the library.
The child uses SDL dummy audio and software display. It captures pre-present
RGBA, dispatches input at SDL_PollEvent, converts original mixed f32 stereo
44100 to 48000 Hz and forwards the original UTF-8 texthook to CaptionV1.
The host drains audio on state polling. The shared ring is bounded. Slow
polling can drop audio, frames and intermediate captions. Auxiliary windows
currently share the latest surface and do not have independent pointer focus.
Controller, pointer cancellation, cursor, IME, popup focus, text replacement,
game-specific saves and movie timing need actual title validation.
The owner requests shutdown on the next event poll, then enforces a bounded
child shutdown. A forced stop may interrupt a private save.

## Developer builds

Use a private .local directory, python .shinki/profiles.py and
python .shinki/audit.py. Build serially with other producers using the
coordinator's exclusive file handle. No publish workflow is included.

* Arch Linux x86_64 uses SDL2, SDL2_ttf, libpng, libsndfile and FFmpeg.
  Set PKG_CONFIG_PATH for a private SDL2_ttf prefix at .local/usr.
  Run bash .shinki/build.sh then bash .shinki/compile.sh and
  python .shinki/stage-linux.py for a local development tree.
  Only SDL2_ttf is staged. Other dependencies use the build system's shared
  library versions including libavcodec.so.63. Preserve worker executable mode.
* Windows uses MinGW GCC, Ninja, .local/ucrt64 with SDL2-compat, SDL3,
  SDL2_ttf, libpng and libsndfile, and an x64 vcpkg FFmpeg prefix.
  Run python .shinki/windows.py PREFIX then ninja -j2 -f .local/windows.ninja.
  Use g++ -std=c++17 -shared -static -I.local
  -I.local/Source/FamilyApi/shinki-emu-abi/include .shinki/core.cpp
  -o .local/win/shinki_emu_ai5_sdl2.dll. Run python .shinki/stage-win.py PREFIX
  with pefile installed. Stage SDL3 explicitly for SDL2-compat dynamic loading.
  Run `python .shinki/diagnostic.py .local/win x86_64-pc-windows-gnu shinki_emu_ai5_sdl2.dll` to inventory the worker and its dependency tree in .local/win. The GNU host
  ZIP is rejected by Manager. Run .shinki/msvc.cmd from the repository
  root to compile the Manager-facing DLL with Visual Studio x64 and
  populate the .local/msvc development tree. Run .shinki/ipc-check.cmd to check cross-process
  transport with the MinGW worker ABI. No GNU libraries link into the host.
* check.c dynamically loads the candidate using the release header. Run it
  from this checkout with the library path. sdl-check.c links hooks.c and
  SDL2 with dummy audio/video. lease-check.cpp exercises ownership without
  game data. These are isolated interface tests.
* For the separate Web fiber adapter, Android API 28 owner, test commands
  and unresolved media dependencies see [portable.md](portable.md). Neither
  constitutes a playable package until the complete worker links and runs.

## Distribution restrictions

GPL v2 text is included in the source, libai5 and nulib. Preserve individual
file grants. The adaptation adds source only. The upstream DotGothic16 and
Noto Sans JP files carry SIL OFL 1.1 notices. Kosugi carries Apache 2.0.
The unchanged wine_tahoma.ttf identifies Larry Snyder (2004), based on
Bitstream Vera Sans (2003), and grants LGPL 2.1 or later in its name table.
See fonts/wine_tahoma.license and the Wine font source reference
https://github.com/wine-mirror/wine/blob/master/fonts/tahoma.sfd.
Confirm the matching source revision and font notices before binary distribution.

No SDL, FFmpeg, libsndfile or other built dependencies are uploaded.
Audit exact codec options, transitive licenses, source and relinking
obligations for each binary package before distribution. Local packages
are for validation only. They have no signed-input receipts or release approval.

The MSVC x64 DLL and separate GNU worker passed installation and selection
with Manager candidate 8c79c44e. Linux built under WSL only. Android and
Web have partial compilation evidence only. No game was tested. See
[coverage.md](coverage.md) and [portable.md](portable.md) for details.

## Worker-inclusive Windows acceptance

A worker directory supplied through `SHINKI_AI5_WORKER` is staged at
`Resources/worker` with the executable, codecs and fonts. Start with an empty
worker directory, compile `ai5.exe`, then run `python .shinki/stage-win.py
FFMPEG_PREFIX [ADDITIONAL_DLL_DIRECTORIES...]`. The helper reads actual PE
imports and includes the dynamic SDL3 dependency for SDL2-compat. Inspect
the closure before distributing any build. Set `SHINKI_COREKIT_ROOT` if
the SDK is not in the sibling corekit directory.

The local December check covered the ABI owner, frame leases, a worker
startup without an IPC handle and 40 packaged resources including 30 DLLs.
The Linux owner now also searches the worker location emitted by build.rs.
The full dependency and font source review and portable builds are outstanding.
