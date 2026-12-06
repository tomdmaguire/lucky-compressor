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
- **Release shape:** Opto releases in two stages, the slow one lengthening with recent reduction (our own model). VCA
  Auto is the SSL's two-capacitor release and the VCA release steps run at their measured time constants, both
  fitted to the SSL dataset (below).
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

## Are the visible settings accurate?

What the controls show, against each classic's manual or measurements. ✓ matches, ≈ close or our own reading of
something the source leaves open, ✗ wrong, — not offered.

| Mode | Setting | Lucky | Classic | |
|---|---|---|---|---|
| FET | Ratios | 4, 8, 12, 20 | 4, 8, 12, 20 (1176 manual) | ✓ |
| FET | Attack range | 20 µs to 0.8 ms | 20 µs to 800 µs (manual) | ✓ |
| FET | Release range | 50 to 1100 ms | 50 ms to 1.1 s (manual) | ✓ |
| FET | Dial 1–7 between the ends | logarithmic | not published | ≈ |
| FET | Input as dB of threshold | 0 to +40 dB | the Input knob, unscaled | ≈ |
| FET | All buttons in | — | all four ratio buttons together | — |
| Opto | Release | two stages, slow 0.5 to 5 s | 0.06 s for 50%, then 0.5 to 5 s (LA-2A manual) | ✓ |
| Opto | Attack | fixed 10 ms | 10 ms quoted; the cell settles over 33–81 ms (Moore) | ≈ |
| Opto | Ratio | fixed ≈3:1 | not fixed; about 4:1 fitted (Yu & Fazekas) | ≈ |
| Opto | Peak Reduction as dB of threshold | 0 to −40 dB | unscaled | ≈ |
| Opto | Compress / Limit | — | switch | — |
| VCA | Ratios | 2, 4, 10 | 2, 4, 10 | ✓ |
| VCA | Attacks | 0.1, 0.3, 1, 3, 10, 30 ms | same labels; measured 0.29, 0.48, 1.4, 3.9, 9.5, 22 ms to 63% (the loop speeds the slow ones, the fast ones are slower) | ≈ |
| VCA | Releases | 0.1, 0.3, 0.6, 1.2 s, at measured time constants | same labels, ≈ time to recover 90% | ✓ measured |
| VCA | Auto | two-capacitor release fitted to the hardware | "100 ms short, 12 seconds long" (SSL) | ✓ measured |
| All | Knee | 2–14 dB, soft | not published (SSL: gradual at low ratios) | ≈ our choice |

Before 2026-12-06 the VCA releases treated the labels as time constants, so 0.3–1.2 s recovered 2.2–2.4× too slowly,
and Auto's slow stage stopped at 1.5 s.

## Measured on the SSL dataset

Burst calibration signals (a −40 dB, 1 kHz burst of 10 ms, 0.1 s or 1 s; about 12 dB of reduction) and the
recorded control voltage, in dB of gain reduction. Settings at 4:1: p009, p048, p010, p049 for the release steps; p009,
p050, p012, p057, p062, p015 for the attacks; p011 (Auto, 0.3 ms attack), checked against p002 (2:1), p020 (10:1)
and p014 (1 ms attack).

- **Release steps.** Time constant (from the time to 50%) and time to recover 90%: 0.1 s → 97 / 225 ms, 0.3 s →
  134 / 312 ms, 0.6 s → 266 / 619 ms, 1.2 s → 495 / 1152 ms. The circuit values in the metadata agree (85, 127, 263,
  564 ms).
- **Auto.** Reduction left after the burst ends:

  | Burst | +0.1 s | +1 s | +3 s | +10 s | 90% recovered |
  |---|---|---|---|---|---|
  | 10 ms | 2.20 dB | 0.72 dB | 0.46 dB | 0.10 dB | 0.17 s |
  | 0.1 s | 3.30 dB | 1.71 dB | 1.10 dB | 0.23 dB | 2.6 s |
  | 1 s | 8.67 dB | 6.70 dB | 4.30 dB | 0.93 dB | 8.8 s |

  Two coupled stores fit all three to 0.02 dB RMS, the same at 2:1, 4:1 and 10:1: a small one charged at the attack
  time that empties only into a large one (τ 52 ms), the large one filling from it (τ 0.77 s) and leaking away
  (τ 4.25 s). This matches the parts: 0.47 µF and 6.8 µF (ratio 14.5, fitted 14.9), and a 750 kΩ leak (5.1 s).
  Averaging two independent followers, as Opto does, can't fit it: a 10 ms peak already leaves a tail for seconds.

Data: Thompson, Benjamin; Heilemann, Michael C. (2026). SSL Bus Compressor Control Voltage Dataset. University of
Rochester. https://doi.org/10.60593/ur.d.31892026.v1, licensed CC BY 4.0. We use the measured figures, not the
audio.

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
3. **VCA:** a knee that softens at lower ratios, and the loop's effect on the attack (see the attack row above).
   Check against the SSL dataset's ramp and burst signals.
4. **FET timing from our 676:** see the dynamics checklist in `docs/676-comparison.md`.

## What we can check against

- **FET:** our Behringer 676, through `tools/Measure.cpp --hardware`.
- **VCA:** Thompson & Heilemann's SSL dataset (https://doi.org/10.60593/ur.d.31892026, CC BY 4.0: credit it): 219
  stereo clips through the hardware at 90 settings, with the gain-reduction control voltage recorded at 44.1 kHz,
  about 270 GB, plus calibration signals (ramps, MLS, bursts) for every setting. Files on Hugging Face
  (`bthomp23/SSL_bus_compressor_control_voltage_dataset`); settings in `metadata/metadata_permutation.parquet`.
- **Opto:** no hardware or dataset. Published behaviour and listening only, unless we borrow or buy an LA-2A-style unit
  (e.g. a Klark Teknik KT-2A or Warm Audio WA-2A).
- Never another plugin's output (`../lucky-labs/docs/lessons.md`: read the licence before measuring someone else's
  product).
