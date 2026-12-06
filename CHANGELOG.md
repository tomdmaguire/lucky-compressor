# Changelog

## v2.0.0

Mixing by ear first, learning in the Lab.

- Compact window: modes, a row with GR, THE LAB and Compare, then the knobs.
- Hovering a mode or a control explains it in an info bar along the bottom (hide it from the ••• menu).
- Compare with uncompressed plays your sound at the compressed sound's loudness. Level match and auto make-up are gone: the compressed sound only changes when you turn a knob.
- New Make-up knob before Mix or Blend. Make-up, Mix and Blend are remembered per mode. Mix's end is labelled Wet.
- Threshold works the same way in every mode (dB, turn left for more); FET's Input and Opto's Peak Reduction show in the Lab.
- The Threshold dial glows softly while the compressor works.
- The Lab opens below the row: your sound with the gain-reduction line, and the test snare with Colour steps (Off, 1×, 5×, 20×). Outside the Lab, FET, Opto and VCA always carry their 1× hardware tone.
- No keyboard shortcuts, so the host keeps every key (S solos in Live).
- The gain-reduction prompt and the Lab's introduction each show once per instance.
- VCA's release follows a real SSL bus compressor, measured in Thompson & Heilemann's SSL dataset (CC BY 4.0). The 0.3, 0.6 and 1.2 s steps now recover as fast as the hardware's (they were more than twice as slow), and Auto lets go of a short peak in about 0.2 s but holds sustained compression for seconds, as the SSL does. Auto's caption shows how long the current reduction takes to recover 90%.
- The website and the plug-in now say plainly what's copied from the classics (their settings, the SSL's release) and what's simplified (one engine underneath, Colour as a taste of their tone).
- Sessions from v1.0.0 open without level match's make-up, so they may be quieter. The removed Level match parameter can no longer be automated.

## v1.0.0

First release.

- Four modes on one set of dials: Clean, FET (think 1176), Opto (think LA-2A) and VCA (think SSL bus compressor), each following its classic's published attack and release ranges, ratios and release behaviour, with its own memory of settings.
- Level match on by default, never pushing peaks above −1 dBFS (if it can't match without doing so, the uncompressed side is turned down instead), predicted from the last 3 seconds of your audio so changes are matched almost at once. With Mix or Blend, the compressed side is matched before it meets the dry signal, so the Mix knob is even across its range. The match is saved with your session.
- Live view of your audio before and after, with the threshold and the gain reduction drawn as a line; the gain-reduction number stays hidden until you ask for it.
- A one-line tip for each mode: what it is and what it's good for.
- The Lab: a real snare through your settings, drawn cycle by cycle. S plays it; C compares it with uncompressed.
- Colour for FET, Opto and VCA, voiced from published measurements of real units and from our own Behringer 676, from Off straight to 1× and on to 20×. Turning it shows the harmonics it adds.
- Compare with uncompressed (C, the hint by the tips, or the ••• menu): your sound without compression at the same loudness; the interface turns grey while you listen.
- Mix (dry to compressed) or Blend (dry at 0 dB, compressed added underneath).
- VST3 and Audio Unit for Apple Silicon and Intel, macOS 13 or newer.
