"""
This module contains build definitions for playing music.
"""

MusicTrackInfo = provider(
    "Information about a music track.",
    fields = {
        "files": "depset of File objects (the audio files)",
    },
)

def _music_track_impl(ctx):
    # This rule just provides the music file. It can also be executable to play
    # just this track. The player reads the title from the file's metadata.
    audio_file = ctx.file.src

    # Runfiles: the music file itself + the player binary
    runfiles = ctx.runfiles(files = [audio_file])
    default_player_runfiles = ctx.attr._player[DefaultInfo].default_runfiles
    runfiles = runfiles.merge(default_player_runfiles)

    # Shell script to invoke the player with this track
    wrapper = ctx.actions.declare_file(ctx.label.name + ".sh")

    player_executable = ctx.executable._player

    ctx.actions.write(
        output = wrapper,
        content = """#!/bin/bash
# Generated runner
PLAYER_BIN="{player_bin}"
AUDIO_FILE="{audio_file}"

if [[ ! -f "$PLAYER_BIN" ]]; then
  echo "Player binary not found: $PLAYER_BIN"
  exit 1
fi

"$PLAYER_BIN" "$AUDIO_FILE"
""".format(
            player_bin = player_executable.short_path,
            audio_file = audio_file.short_path,
        ),
        is_executable = True,
    )

    return [
        DefaultInfo(
            executable = wrapper,
            runfiles = runfiles,
        ),
        MusicTrackInfo(
            files = depset([audio_file]),
        ),
    ]

music_track = rule(
    implementation = _music_track_impl,
    attrs = {
        "src": attr.label(allow_single_file = [".mp3", ".wav"], mandatory = True),
        "_player": attr.label(
            default = Label("//tools/player:player"),
            executable = True,
            cfg = "target",
        ),
    },
    executable = True,
)

def _music_playlist_impl(ctx):
    # Collect all audio files from dependencies. The player reads each track's
    # title from the file's own metadata.
    all_files = []
    args_parts = []
    for track in ctx.attr.tracks:
        if MusicTrackInfo in track:
            info = track[MusicTrackInfo]
            all_files.append(info.files)
            for f in info.files.to_list():
                args_parts.append('"{}"'.format(f.short_path))

    collapsed_files = depset(transitive = all_files)

    # Create a wrapper script that runs the player with all files
    wrapper = ctx.actions.declare_file(ctx.label.name + ".sh")
    player_executable = ctx.executable._player

    ctx.actions.write(
        output = wrapper,
        content = """#!/bin/bash
# Generated playlist runner
PLAYER_BIN="{player_bin}"
ARGS=({args})

if [[ ! -f "$PLAYER_BIN" ]]; then
  echo "Player binary not found: $PLAYER_BIN"
  exit 1
fi

"$PLAYER_BIN" "${{ARGS[@]}}" "$@"
""".format(
            player_bin = player_executable.short_path,
            args = " ".join(args_parts),
        ),
        is_executable = True,
    )

    runfiles = ctx.runfiles(files = collapsed_files.to_list())
    runfiles = runfiles.merge(ctx.attr._player[DefaultInfo].default_runfiles)

    return [
        DefaultInfo(
            executable = wrapper,
            runfiles = runfiles,
        ),
    ]

music_playlist = rule(
    implementation = _music_playlist_impl,
    attrs = {
        "tracks": attr.label_list(providers = [MusicTrackInfo]),
        "_player": attr.label(
            default = Label("//tools/player:player"),
            executable = True,
            cfg = "target",
        ),
    },
    executable = True,
)
