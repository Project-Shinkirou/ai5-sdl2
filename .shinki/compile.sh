set -eu
mkdir -p .local/package
python .shinki/profiles.py
g++ -std=c++17 -shared -fPIC -fvisibility=hidden -Wall -I.local -I.local/Source/FamilyApi/shinki-emu-abi/include .shinki/core.cpp -o .local/package/libshinki_emu_ai5_sdl2.so -ldl -pthread
