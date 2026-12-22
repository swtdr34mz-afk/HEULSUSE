# Notes for working on HEULSUSE (the plugin)

## Working rules (several chats work on these repos at the same time)

- Before you start: list the open PRs (`gh api repos/swtdr34mz-afk/HEULSUSE/pulls?state=open --jq '.[]|[.number,.title]'`).
  If one already covers the same topic, build on its branch instead of opening a second PR.
- Notes go only under `## Unreleased` in CHANGES.md, one point per line (`[minor]` / `[major]` for a bigger step,
  `<!-- no-announce -->` for no Discord post). Never touch VERSION: the release sets it after the merge.
- Shared code (`SwtdHelp.h` ...) lives in swtdr34mz-afk/swtd-common (the submodule `common/`); `src/Swtd*.h` forward there.
- Open the PR when the work is done and stop there: `automerge` merges it once the build is green, the release follows.
  The label `hold` keeps a PR from merging.
- Save tokens: short outputs (`--jq`, `tail`), no long logs, nothing checked twice.

## This repo
- Start with HANDOFF.md.
- `dsp/Tapes.h`: the recording session: `Players` (source, entry, scoop, vibrato, effort), `Hand` (struck, plucked, bells), the
  `body` (curve + resonances + vowels, minimum phase), stereo strips with a seamless loop of 4.5 s. `dsp/Presets.h`: the 12
  instruments (one block each), body curves in `Curves.inc` (`tools/fit`). `dsp/Heul.h`: plays them (12 notes, velocity, drive
  per voice, transport, glue, hall, the four effects, guard at -3 dBFS) and the `Library` all instances share. No JUCE.
  NO noise sources (hiss, radio, breath) and no per-key randomness: unwanted. Keep the tests' limits (key to key, clicks with 8-note chords, no two presets alike).
- The panel's pictures (`res/`) come from the 3D scene in `tools/design/`; the window (`hs_ui::Window`) is drawn live.
- Tests: `cmake -B build-tools -DHS_TOOLS=ON` - `hs_engine_test [dir]` (every preset, the rules; with a dir it writes
  the presets as WAVs), `hs_render out.png [scale] [preset] [seconds]` (the panel as a picture, its tests).
- A PR with the label `test` builds Windows only (a version to listen to).
