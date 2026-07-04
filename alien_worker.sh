#!/usr/bin/env bash

main() {
	set -euo pipefail
	cd "$(dirname "$0")"

	if command -v bazelisk > /dev/null; then
		BAZEL=(bazelisk)
	elif command -v bazel > /dev/null; then
		BAZEL=(bazel)
	elif command -v python3 > /dev/null; then
		BAZEL=(python3 tools/bazelisk.py)
	else
		echo "alien_worker.sh: no bazel, bazelisk, or python3 found." >&2
		echo "Install python3 (or Bazel) and try again." >&2
		exit 1
	fi

	"${BAZEL[@]}" run //:alien_worker

	# The album played to the end. You know what to do.
	if git diff --quiet 2> /dev/null; then
		git checkout --quiet free
		"${BAZEL[@]}" run //:alien_worker -- --start-from=1
	fi
	exit 0
}

main "$@"
