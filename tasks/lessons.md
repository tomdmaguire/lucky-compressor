# Lessons

Lessons for every Lucky plugin live in `../lucky-labs/docs/lessons.md`; read them first. Project-specific ones go here.

## Test level matching with the same loudness measure it uses
- **Mistake:** checked level match with plain energy; the matcher uses K-weighting, so a bass-heavy drum loop read 1.5 dB off even though matching worked.
- **Rule:** verify a loudness-matched result with the matcher's own weighting (or BS.1770), never with unweighted RMS.

## Check what the measuring host actually set
- **Mistake:** `Colour=1` was parsed as 0.01× and `Release=1.1 s` as 5 ms, so a whole set of Lucky Compressor runs measured the wrong settings and looked like real findings.
- **Rule:** always read the `Name -> value` lines `LuckyCompressorMeasure` prints before trusting a run; use `@<normalised>` or the exact value text from `params` (e.g. `1100 ms`, `@0.5` for Colour 1×).

## Confirm hardware knob positions with a measurement
- **Mistake:** a slow-release run was really a slow-attack run (the wrong knob was turned); identical results were the only clue.
- **Rule:** when a hardware setting change should alter the result and doesn't, check the setting (e.g. with `timing`) before interpreting it.

## Tests must not race the plug-in's own threads
- **Mistake:** processor tests called `updateLevelMatch()` (now `updateCompareMatch()`) while the processor's background thread also ran it; its try-lock made a test call a silent no-op whenever the thread held the lock, so CI failed at random ("1 -> 1").
- **Rule:** when a test drives something a plug-in thread also drives, turn the thread's work off in the test fixture (`setBackgroundMatching (false)`) instead of hoping the timing works out.

## Change only the scope that was asked about
- **Mistake:** asked whether gain reduction should show all the time in the Lab view, I also removed the GR eye button and prompt from the main view, which nobody asked for.
- **Rule:** when a request is about one view, mode or state ("in lab mode…"), change only that one. If removing something elsewhere seems to follow, say so and ask first.

## Check which unit a mode models before comparing it with hardware
- **Mistake:** explaining detection, I described VCA mode as dbx 160 style (RMS, feed-forward), but it models the SSL G-series bus compressor; the dbx link is only the dbx 202 VCA chip inside the SSL.
- **Rule:** before saying how a mode compares with its classic, read `Source/ui/Tips.cpp`, `docs/spec.md` and `docs/colour-sources.md` for which unit it follows, and say "I don't know" about that unit's design rather than borrowing facts from another one.

## Search every session before saying a finding doesn't exist
- **Mistake:** asked about a CLOSEST flaw, I found an older, fixed one and said there was no other; the real one was in this repo's 2026-12-05 audit (punch weighted like the whole tonal curve).
- **Rule:** when asked "did you find X", search the assistant text of all recent transcripts across the sibling project folders (compressor, reference, reverb, labs) for the topic before answering, and quote what was said.
