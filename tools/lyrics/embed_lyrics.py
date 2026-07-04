#!/usr/bin/env python3
"""Embeds line-level synchronized lyrics (ID3v2 SYLT) into mp3 files.

The word-level enhanced LRC sidecar next to each mp3 (produced with e.g.
quicklrc.com) is the source of truth. This tool collapses it to one entry
per line and writes it as a SYLT frame (millisecond timestamps, content
type "lyrics"), leaving every other tag (USLT, TIT2, APIC, ...) untouched.
Word-level SYLT is deliberately not written: players that support SYLT
expect one entry per line and would render per-word entries one word per
line.

Requires mutagen: pip install mutagen

Usage:
  embed_lyrics.py [--check] <track.mp3 | track_dir> ...

With --check, no files are modified; the embedded SYLT is compared against
the sidecar and mismatches are reported.
"""

import re
import sys
from pathlib import Path

from mutagen.id3 import ID3, SYLT, Encoding

TIMESTAMP = re.compile(r"\[(\d+):(\d{1,2})(?:[.:](\d{1,3}))?\]")
WORD_TAG = re.compile(r"<\d+:\d{1,2}(?:[.:]\d{1,3})?>")
OFFSET_TAG = re.compile(r"\[offset:\s*([+-]?\d+)\]", re.IGNORECASE)


def parse_lrc(content):
    """Returns [(ms, line_text)] sorted by time, word tags stripped."""
    lines = []
    offset_ms = 0
    for raw in content.splitlines():
        raw = raw.strip()
        if not raw:
            continue
        offset = OFFSET_TAG.match(raw)
        if offset:
            offset_ms = int(offset.group(1))
            continue

        stamps = []
        pos = 0
        while True:
            m = TIMESTAMP.match(raw, pos)
            if not m:
                break
            minutes, seconds, frac = m.group(1), m.group(2), m.group(3)
            ms = (int(minutes) * 60 + int(seconds)) * 1000
            if frac:
                ms += int(frac) * 10 ** (3 - len(frac))
            stamps.append(ms)
            pos = m.end()
        if not stamps:
            continue  # ID tag ([ti:...], [ar:...]) or plain text; skip

        text = " ".join(WORD_TAG.sub(" ", raw[pos:]).split())
        for ms in stamps:
            # Positive LRC offsets show lyrics sooner.
            lines.append((max(0, ms - offset_ms), text))
    lines.sort(key=lambda entry: entry[0])
    return lines


def collapsed_lyrics(mp3_path):
    lrc_path = mp3_path.with_suffix(".lrc")
    if not lrc_path.exists():
        return None
    return parse_lrc(lrc_path.read_text(encoding="utf-8"))


def embed(mp3_path, lines):
    tags = ID3(mp3_path)
    tags.delall("SYLT")
    tags.add(
        SYLT(
            encoding=Encoding.UTF16,
            lang="eng",
            format=2,  # millisecond timestamps
            type=1,  # lyrics
            desc="",
            text=[(text + "\n", ms) for ms, text in lines],
        )
    )
    tags.save(v2_version=3)


def check(mp3_path, lines):
    tags = ID3(mp3_path)
    frames = tags.getall("SYLT")
    if not frames:
        return "no SYLT frame embedded"
    embedded = [(ms, text.rstrip("\n")) for text, ms in frames[0].text]
    if embedded != lines:
        return f"SYLT has {len(embedded)} entries, sidecar collapses to {len(lines)}; content differs"
    return None


def target_mp3s(args):
    """Yields (mp3_path, explicit); directory scans are not explicit."""
    for arg in args:
        path = Path(arg)
        if path.is_dir():
            for mp3 in sorted(path.glob("*.mp3")):
                yield mp3, False
        else:
            yield path, True


def main():
    args = sys.argv[1:]
    check_only = "--check" in args
    args = [a for a in args if a != "--check"]
    if not args:
        print(__doc__.strip(), file=sys.stderr)
        return 2

    failures = 0
    for mp3_path, explicit in target_mp3s(args):
        lines = collapsed_lyrics(mp3_path)
        if lines is None:
            if explicit:
                print(f"{mp3_path}: no .lrc sidecar, skipped")
            continue
        if not lines:
            print(f"{mp3_path}: sidecar has no timestamped lines, skipped")
            continue
        if check_only:
            problem = check(mp3_path, lines)
            if problem:
                print(f"{mp3_path}: MISMATCH — {problem}")
                failures += 1
            else:
                print(f"{mp3_path}: OK ({len(lines)} lines)")
        else:
            embed(mp3_path, lines)
            print(f"{mp3_path}: embedded {len(lines)} lines")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
