# Lyrics

Each track's synchronized lyrics live in a **word-level enhanced LRC**
sidecar next to its mp3 (`initial_commit/initial_commit.lrc`, ...), produced
with [quicklrc.com](https://www.quicklrc.com). The sidecar is the source of
truth and is committed to the repo.

For portability — so a downloaded mp3 shows synced lyrics in any player that
supports them (MusicBee, Musicolet, Navidrome, ...) — the lyrics are also
embedded in the mp3 itself as an ID3v2 `SYLT` frame. Players expect one SYLT
entry per line, so `embed_lyrics.py` collapses the word-level sidecar to
line level; the pre-existing unsynchronized `USLT` frame (full written
lyrics) is left untouched. The terminal player reads the embedded SYLT.

## Workflow

1. Produce a word-level `.lrc` with quicklrc.com and save it next to the mp3
   as `<basename>.lrc`.
2. Embed it (requires [mutagen](https://mutagen.readthedocs.io):
   `pip install mutagen`):

   ```sh
   tools/lyrics/embed_lyrics.py initial_commit/          # a track dir
   tools/lyrics/embed_lyrics.py path/to/track.mp3        # or a single file
   ```

3. Verify and commit **both** the `.lrc` and the mp3:

   ```sh
   tools/lyrics/embed_lyrics.py --check initial_commit/
   ```

Re-run the tool whenever a `.lrc` changes; the SYLT frame is replaced
idempotently and the tag stays ID3v2.3.
