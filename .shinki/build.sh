set -eu
meson setup .local/native -Dshinki=true --prefix="$PWD/.local" --reconfigure
ninja -j2 -C .local/native
