# Portable build checkpoint

Base 7c9a145. The desktop builds remain the only full engine binaries.

## Web Worker v3

The worker opens one instance. The adapter mounts /game in MEMFS, lazily
serves source reads through host.readAt and persists modified files beneath
.shinki/ai5win/ only. The original player runs in an Asyncify fiber.
Statement dispatch, polling, game ticks and SDL delays return control to
CoreKit's cooperative_pump. The main thread does not run a second VM.
Long synchronous decodes, archive access and native modal UI can still stall
a tick. The 2048 checkpoint budget is not a wall-time guarantee. The original
mixer callback runs on the Worker clock, passes through the SDL 44.1 to
48 kHz converter, and feeds CoreKit portable audio. It requires a 48 kHz host
with consumption feedback. Existing CPU frames and caption paths are shared.
As on desktop, auxiliary windows use the latest frame and do not have
independent focus. A fresh Worker isolates process-global state after close.

Web output uses the CoreKit c727bf1 session.cpp, bindings.js and portable.js.
Use the matching ABI headers under Source/FamilyApi/shinki-emu-abi/include.
Set EM_CONFIG to a private Emscripten config, EM_CACHE to .local/emcache,
EMCC_CORES=1, and put the selected emcc and em++ on PATH. Use the batch
build lock for compilation. From the repo root run

    python .shinki/portable.py web --prefix PATH_TO_WASM_STATIC_PREFIX

The script embeds fonts under /fonts, builds the original upstream sources
and outputs the Manager web adapter plus a stored-entry ZIP only after a
successful link and a real Wasm ABI query. Output currently unverified.
A separate MEMFS check, without a VM, uses

    emcc web/fs-check.c "$EMSDK/upstream/emscripten/system/lib/compiler-rt/stack_ops.S" -O1 -nostdlib -L.local/emcache/sysroot/lib/wasm32-emscripten -lstubs -lc -ldlmalloc -lnoexit -sERROR_ON_UNDEFINED_SYMBOLS=1 -sMODULARIZE=1 -sEXPORT_ES6=1 -sEXPORTED_RUNTIME_METHODS=FS -sFORCE_FILESYSTEM=1 -sENVIRONMENT=node --no-entry -o .local/fs-check.mjs
    node web/files-check.mjs

The smoke command above uses matching SDK cache copies of libc, stubs,
dlmalloc and noexit plus the official stack_ops.S. This avoids the Windows
command length failure (WinError 206) while building compiler-rt from scratch.
The full Web producer still requires the normal matching system libraries,
including compiler-rt and libc++, in addition to the media prefix.

## Android arm64

Set ANDROID_NDK_HOME to a Windows NDK including API 28. Run

    clang++ --target=aarch64-linux-android28 -std=c++17 -fPIC -shared -static-libstdc++ -fvisibility=hidden -I.local -I.local/Source/FamilyApi/shinki-emu-abi/include .shinki/core.cpp -landroid -ldl -Wl,--no-undefined -o .local/portable/libshinki_emu_ai5_android.so
    python .shinki/portable.py android --prefix PATH_TO_ARM64_STATIC_PREFIX

The first command uses the NDK compiler and requires profiles.py to have
generated .local/profiles.inc. It verifies just the ABI owner. The second
also builds the worker and needs all target dependencies.

The API 28 owner loads sibling libai5_runtime.so using RTLD_LOCAL and
runs the VM on a thread. The runtime embeds four fonts and uses private
paths, local termination and restart handling, and clocked PCM submission
to the existing host bridge. No PIE, working directory change or loose
font deployment is required. Manager must extract both libraries together.
A restart requires actual unloading of the previous runtime image.
Device validation must cover unloading, SDL isolation, cleanup, private
saves and cancellation. No APK or complete Android ZIP was built.

NDK 30.0.16248370 linked the AArch64 owner with no undefined references
outside system libraries. runtime.c and fonts.S compiled separately.
Six modified translation units passed syntax checks. The shared build
lock was busy for the extended check. Under the lock run

    python .shinki/crosscheck.py D:/Scoop/User/apps/vcpkg/current/installed/x64-windows/include --android-only

Web inventory found SDL2, SDL2_ttf and FreeType archives, but no complete
matching FFmpeg, libsndfile, PNG and zlib closure. No sibling artifacts
were copied. The existing Web partial build remains the verification limit.

## Dependency and test boundaries

For both platforms the supplied prefix must provide target headers and
static SDL2 with dummy backends, SDL2_ttf, FreeType, FFmpeg avformat,
avcodec, swscale, swresample and avutil, libsndfile, libpng16 and zlib.
Additional codec dependencies go through repeated --extra-archive arguments.
The full prefix was absent from the checked local SDKs. Windows import
libraries and Arch shared objects are incompatible with these target ABIs.
No fallback to the SDL mixer or omission of the movie engine is permitted.
No whole foreign SDK, global package or system library was installed.

The object audit .shinki/crosscheck.py takes an FFmpeg include path. It
requires EMSDK and ANDROID_NDK_HOME, the private EM_CACHE above, and
the existing local SDL2, SDL_ttf, sndfile and libpng API declarations in
.local/ucrt64/include. It uses the Emscripten and NDK system headers.
Reusing existing vendor API declarations only tests translation, not target
library compatibility. The generated relocatable objects are not playable.
The audit checks main, VM, audio mixer, movie, text, asset, hooks and
libai5 archive, MES and PNG sources on each architecture. Web adds the ABI
owner, fiber and real CoreKit browser session. Other upstream translation
units are included in the production build script, not in this subset.
No original sample was found. No game, save or compatibility claim.
