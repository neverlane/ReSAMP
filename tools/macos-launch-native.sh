#!/bin/sh
set -eu
GAME_DIR=${GTA_GAME_DIR:-"$(cd "$(dirname "$0")/../../../../Desktop/gta_neverlane/v2" && pwd)"}
cd "$GAME_DIR"
exec "$GAME_DIR/gta_sa_native" -w "$@"
