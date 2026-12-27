# AI5-SDL2 1.5.0-shinki-1 build inputs

The nearest stable upstream tag is 1.5.0. The source commit is 5530d045a24b7d53ef9c97626420a3bc595b0efd. Keep the two Git submodule revisions recorded by the producer. The worker uses upstream SDL2 and the original mixer. Package checks do not establish game compatibility.

Windows uses the private DLL set in windows-dependencies.json. Build the player with Meson and pkg-config from the pinned UCRT64 imports, then set SHINKI_AI5_WORKER for the MSVC ABI build. Windows uses the upstream movie fallback without FFmpeg.

On Linux build the shared media dependencies into an isolated prefix. Use FFmpeg 7.1.2, SDL2 2.32.10, SDL2_ttf 2.24.0, FreeType 2.15.0, libpng 1.6.59 and libsndfile 1.2.2. Set PKG_CONFIG_LIBDIR and CMAKE_PREFIX_PATH to that prefix. Give the private libraries an origin-relative RUNPATH. Supply a native-inputs.json file via SHINKI_AI5_LINUX_INPUTS listing the regular files under their SONAMEs and the original license notices. The CoreKit resolver must process the executable under Resources and its transitive dependencies. The player uses the system C library and zlib.

The Web prefix uses Emscripten ports for SDL2, SDL2_ttf, FreeType, HarfBuzz, libpng and zlib. Build static FFmpeg and libsndfile with the same Wasm sysroot. Use portable.py web with --prefix, --kit and --extra-archive pointing at libharfbuzz.a. Run web_check.py with a Manager checkout at .local/manager. Both Linux and Web use libsndfile without external codecs and FFmpeg with a reduced decoder set. Check actual media formats per game before claiming playback support.

The media-sources.json hashes bind the source archives included with the release.
