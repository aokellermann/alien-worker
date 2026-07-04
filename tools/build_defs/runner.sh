#!/bin/bash
# Wrapper to invoke the player binary with the correct path.
# The player binary location is determined by Bazel's runfiles.

# $1 is the path to the audio file, passed by the sh_binary args.

# Find the player binary. It should be in the runfiles.
# We adapt to the location of the player binary relative to the workspace root.
PLAYER_BIN="./tools/player/player"

if [[ ! -f ${PLAYER_BIN} ]]; then
	echo "Error: Player binary not found at ${PLAYER_BIN}"
	exit 1
fi

"${PLAYER_BIN}" "$@"
