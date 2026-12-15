#!/bin/sh
# Run the SDL test executable with original data and throwaway copies of saves.
set -eu
if [ "$#" -ne 2 ]; then
    echo "Usage: $0 /path/to/sdl-test /path/to/STUNT-data" >&2
    exit 2
fi
source_dir=$(cd "$(dirname "$0")/../.." && pwd)
data=$(cd "$2" && pwd)
profile=$(mktemp -d)
trap 'rm -rf "$profile"' EXIT
mkdir "$profile/SAVES"
ln -s "$data/DATA" "$data/MENUDATA" "$profile/"
cp "$data"/SAVES/*.DAT "$profile/SAVES/"
SDL_VIDEODRIVER=dummy SDL_AUDIODRIVER=dummy STUNT_REPLAY="$source_dir/vita/tests/stage1.bin" \
    "$1" "$profile"
