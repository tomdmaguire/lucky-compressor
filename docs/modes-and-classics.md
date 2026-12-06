# The modes and their classics

Written 2026-12-06, after a review prompted by Goodhertz's critique of an AI-made plugin clone ("good at averages").
The UI keeps "think 1176 / LA-2A / SSL bus compressor": the names say what each mode aims for and how to use it, not
that it emulates the unit.

## One compressor underneath

Every mode runs the same `Compressor`: a **peak** detector (the louder of left and right, each sample), **feed-forward**
(it measures the input, not the output), a soft-knee gain computer, and one-pole attack and release in dB. The modes
differ only in what sits on top:

- **Ranges and steps:** each classic's attack, release and ratio settings (`Modes.h`).
- **Knee:** Clean 6 dB, FET 2 dB, VCA 3 dB, Opto 14 dB.
- **Release shape:** Opto and VCA Auto release in two stages, the slow one lengthening with recent reduction. This is
  the one place a classic's behaviour is modelled rather than its specification.
- **Colour:** each mode's harmonics (and Opto's EQ), from published figures and our 676 (`docs/colour-sources.md`).

At matching settings, FET and VCA give the same gain reduction apart from their knees. The classics differ most in
how they hear the signal, which we don't model yet:

| Mode | Classic | Classic's detection | Classic's wiring | Lucky now |
|---|---|---|---|---|
| FET | 1176 | Peak | Feedback (detector hears the output) | Peak, feed-forward |
| Opto | LA-2A | Averaging, from the slow light cell; HF emphasis in the side chain (R37) | Feedback | Peak, feed-forward |
| VCA | SSL G bus | Peak, louder channel drives both (likely: forum circuit descriptions, and the paper's peak model fits) | A loop through a side-chain copy of the audio VCA; the loop speeds up the set attack times | Peak, feed-forward |

SSL facts are from Thompson & Heilemann (DAFx26, arXiv 2606.18573), who measured a 1991 G384: audio VCAs THAT
202-series, side-chain VCAs dbx 2151, "effective attack times are greatly accelerated by the loop gain of the control
circuit", "the onset of compression is gradual, particularly at lower ratios" (close to a hard knee at 10:1), Auto
release "a two-pole filter". The paper doesn't describe the rectifier. The dbx 160 is a different VCA compressor
(true RMS, feed-forward); only the VCA chip family is shared.

## Measured and decided

- **RMS detection for Opto: not worth it.** On `Resources/TestSnare.wav` (−6 dBFS peak, fourth of four hits, body at
  6.2 dB of reduction), RMS moved the crack's reduction from 2.2 dB to 1.3–1.5 dB and left the body unchanged; only a
  50 ms window changed the tail (4.8 against 3.5 dB). Opto's fixed 10 ms attack already averages. The window would also
  have no published source.
- **Detector type matters with fast attacks.** With a near-instant attack, peak flattens a snare's crack and RMS lets it
  through (several dB of difference); with Opto's 10 ms attack the difference is about 1 dB.

## Ideas, roughly by impact

Measure each first with a scratch build of `Compressor.cpp` against the test snare, then on hardware or data where it
exists.

1. **Feedback for FET and Opto** (already in `spec.md` under Later). Base it on the published circuits.
2. **The light cell for Opto:** attack and release that depend on how hard and how long it has been driven (only the
   release does now), and the side chain's HF emphasis.
3. **VCA:** a knee that softens at lower ratios, and the loop's faster effective attack. Check against the SSL dataset.
4. **FET timing from our 676:** see the dynamics checklist in `docs/676-comparison.md`.

## What we can check against

- **FET:** our Behringer 676, through `tools/Measure.cpp --hardware`.
- **VCA:** Thompson & Heilemann's SSL dataset (https://doi.org/10.60593/ur.d.31892026): 219 stereo clips through the
  hardware at 90 settings, with the gain-reduction control voltage recorded at 44.1 kHz, about 270 GB. Confirm the
  licence on Figshare before using it.
- **Opto:** no hardware or dataset. Published behaviour and listening only, unless we borrow or buy an LA-2A-style unit
  (e.g. a Klark Teknik KT-2A or Warm Audio WA-2A).
- Never another plugin's output (`../lucky-labs/docs/lessons.md`: read the licence before measuring someone else's
  product).
