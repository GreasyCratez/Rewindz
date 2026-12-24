# Rewindz: design notes

## What it had to be
Everything people reach for in tape and VHS effects, in one place, and playable. What the well known ones share: wow and
flutter, saturation, noise, dropouts, a choice of machines, tape stop, generation loss. What few have together: faults that
only video tape has, a transport you can hold, reverse and program, and one knob that ages the lot.

Neighbours in the family, so the differences stay clear: GenLoss is a pedal with a small set of controls, Mixtapez is a
synthesizer that plays from worn media, Dustz is a phrase sampler's effects section. Rewindz is the only one with a tape
you can move.

## Facts used
- Linear VHS sound: about 50 to 70 Hz up to 8 to 11 kHz at SP, up to about 6 kHz at EP; around 45 dB of range, wow and
  flutter around 0.2 %. Hi-Fi: 20 Hz to 20 kHz, 80 to 90 dB, a few thousandths of a percent, but recorded by the picture's
  drum, so tracking errors reach it. Sources: Sencore Tech Tip 190, "How VCR Hi-Fi Stereo Works"; Videomaker; digitalFAQ.
- Tape saturation as hysteresis plus a ceiling, with bias: Chowdhury, "Real-time physical modelling for analog tape
  machines", DAFx 2019, for the ideas. No code was taken: the operators here (play operators, a Prandtl-Ishlinskii model)
  are a different and cheaper method.
- Wow, flutter, dropouts and tape noise as separate, measurable parts: arXiv 2305.16862.

## Decisions
- Drive keeps the level: a sound at -12 dB stays where it is, louder ones are squeezed. A slow level keeper turns the wet
  sound down when it is louder than the input, and never up.
- Noise is gated with the music by default. Nobody wants a hissing master channel by surprise.
- Chance is computed from the place in the song, so a bounce is the same as what was heard.
- The faults that only make sense with a picture (Tracking, Tear, Buzz) run at the real field rate, 59.94 or 50 Hz.
- Moves lift the head and set it down with a crossfade, so there are no clicks: largest step in the tests 0.05 on a 0.3 sine.
- Speed changes while playing (Varispeed) stay in time by splicing where the waveform fits.
