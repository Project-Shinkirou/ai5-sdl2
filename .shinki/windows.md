# Windows candidate

The upstream base is 1.5.0 (1dfe835ceff2ecd62aa75ced91f11450dd75d1d2). The adapter includes 5530d045a24b7d53ef9c97626420a3bc595b0efd.
The local attribution file proposes sequence 1 for package verification. Check the allocation before tagging.

Build the Windows player using Meson with -Dshinki=true --buildtype=release and a matching MinGW pkg-config environment. Keep its DLL imports dynamic. Set SHINKI_AI5_WORKER to the staged directory containing the player, its private DLLs including SDL3 for sdl2-compat, engine resources and dependency notices. Use a separate MSVC x64 developer prompt for the ABI library. Set SHINKI_COREKIT_ROOT to the CoreKit checkout.

Run the locked producer from the repository root.

    python .shinki/core-ci.py --target x86_64-pc-windows-msvc --mode standalone --out ../candidate-input
