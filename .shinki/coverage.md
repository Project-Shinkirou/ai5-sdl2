# Port baseline
Upstream nunuhara/ai5-sdl2 5530d045a24b7d53ef9c97626420a3bc595b0efd
with libai5 9b490c3d311ff9f8c61a9ccca9a5fd419bfd926a and nulib
e007d00c8ca8cca402c64e99e8deb1259fadb1a3. GPL v2 license files.
Only README profiles yuno, yuno-eng, doukyuusei, doukyuusei2, kakyuusei,
isaku, shuusaku and aishimai. No inferred compatibility from other source files.
All VM statements, expressions, game-specific callbacks, animation, archive,
audio and save branches inherited unchanged, none exercised on game data.
First adapt process ownership and SDL, then ABI discovery and package checks.
No browser entry in upstream. Blocking recursive VM and process globals.

## Local checkpoint 2026-12-23

The upstream dispatch audit (audit.py and dispatch.csv) records 659 explicitly
indexed expression, statement, sys and util entries including NULLs, shared
macros and game overrides. YU-NO English shares the YU-NO table. Shuusaku
declares sys = {0}. This inventory is not a branch execution count.
Both profiles and VM sources remain upstream. No supported entrance INI found
in E:\Games for AI5ENG, AI5WIN, AIWIN or SYUUSAKU. No game or save tests.

| Layer | Result | Limit |
| --- | --- | --- |
| Linux x86_64 Arch | Meson/Ninja 73/73 including FFmpeg 63, libai5, nulib, SDL2_ttf, original mixer. Staged ldd has no missing entries. | System dependencies, native Linux outside WSL untested. |
| Windows x86_64 MinGW | Ninja 71/71 including vcpkg avcodec 62, SDL2-compat, SDL3, original mixer. Worker argument guard exits 2 with system-only PATH. | GNU package target, MSVC distribution untested. |
| ABI | Both loaders built against 0.7.0 headers reject v3, accept v4 layout2, expose CPU and audio markers, reject non-game directory. | No positive probe. |
| SDL | Both dummy drivers passed 32x32 RGBA readback, pointer movement, caption, 4444 f32 samples after 44.1 to 48 kHz conversion. | Subsystem checks only. |
| Ownership | Windows lease-check passed pending, ready, unchanged, Enter mapping, cancellation, post-close read and release. | No interactive session. |
| Manager 0.7.0 | 7adbee3900d7bdc53e78d1cd34730be0cc73b5e2 official Windows headless --core win.zip --game-dir empty --frames 1 --audio-device nullaudiodevice returned SHINKI_EMU_GAME_ENGINE_UNRECOGNIZED before loading. | New family and detection needed. |
| macOS, Android, iOS, OpenHarmony, Worker/WASM | Not built. | No native target validation or cooperative browser implementation. |

ZIP manifest and all payload SHA-256 values checked locally with verify.py.
The private artifacts are outside Git.

* .local/linux.zip 11 files c939bc996cce22745f57a26a064a6552fbd0aec0765ce81f4447ed4fc94f8b68
* .local/win.zip 41 files 2861ee4b722a785f5e41c39e28eae54dcf93e9c3e5755fe63db7f97c52c0c931

Pending coordinator decisions include family registration, official target
and worker execution policy, producer ownership and license review. No CI,
publication or external repository changes.

## Portable follow-up from 7c9a145

* Emscripten 6.0.6 with SDK LLVM 24 and a local cache. Ten target C units
  plus core.cpp, fiber.c and unmodified CoreKit session.cpp compiled.
  wasm-ld -r produced .local/portable/ai5-web-partial.o (13,754,567 bytes).
  llvm-nm reports shinki_emu_query, step, ai5_web_finished, ai5_worker_main
  and vm_exec_statement. TTF_Init, avformat_open_input, sf_open_virtual
  and png_read_info remain unresolved by design at this stage.
* Real Emscripten MEMFS with node web/files-check.mjs passed lazy read,
  isolated overlay, deduplication, deletion and close. The harness supplies
  the file callbacks only. No game, VM execution or full Worker is claimed.
* Android NDK 30.0.16248370, arm64 API 28. Linked the ABI owner using
  --no-undefined. llvm-readelf confirms ELF DYN AArch64, global
  shinki_emu_query. .local/portable/libshinki_emu_ai5_sdl2.so SHA-256
  c4e87935b285d2c6e6422d4fa7f8ec76684f8102fdf81258bb34329504d59c5c.
  Ten Android worker translation units linked with ld.lld -r into
  .local/portable/ai5-android-partial.o (278,336 bytes).
* Both production scripts reject incomplete target prefixes before packaging.
  No Android installation, full Web link or launcher validation. Remaining
  deployment prerequisites and limitations are in portable.md.
* The Windows ABI owner recompiled and check.exe again accepted layout 2,
  CPU frames and negative probe. The previous two desktop packages are
  unchanged. No original game tests, CI, tags or external distribution.

## Windows Manager installation follow-up

VS 19.52.37032 /MT x64 and LINK 14.52 produced the ABI owner with
shinki_emu_query and only KERNEL32.dll imported. The separate GNU ai5.exe
and media libraries retain their original toolchain. No GNU target
allowlist change is needed. MSVC/MinGW IPC checked events, PCM, captions
and frames across an 8582200-byte mapping without an audio device.
The release-header loader and lease checks passed. Manager candidate
8c79c44e isolated_install passed 1/1 in 27.61 seconds including preview,
staging, installation, verification and ai5win selection. This covers
installation only. No matching original game was available.

.local/msvc.zip (41 payload files) SHA-256
671404c56e499642407a712622db02d80ac374727c5878d750af2b24718281c5
Local evidence includes msvc-install.log, owner-msvc.txt and msvc-build.log.
