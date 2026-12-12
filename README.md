<!-- SPDX-License-Identifier: AGPL-3.0-or-later -->
# PhonemeTaylor

**A Speak & Spell scat and rap synth for the M-VAVE FM-1.** Real recorded syllables, coded as LPC like a Speak & Spell, sung on whatever
keys you hold, walked into phrases that rhyme, and chopped up live. In KEYS mode your hands are the flow: each press sings a syllable, holds
its vowel while the key is down, and rhymes when it lands where a rapper would rhyme. A mouth beat made of the voice's own consonants, an
echo and reverb, and MIDI in with clock sync.

Free, made to share, not for sale. Test builds: run in an emulator and on the host, and parts on a real FM-1; see `PHONEMETAYLOR.md` for
the controls, what's been tested, and how to build. `RECORDING.md` is how to record a voice of your own for it.

The working name is a pun on "tailor" and on Shooby Taylor, the human horn.

## Credits

Everything here stands on other people's work. Thank you.

- **Dinghy**, the FM-1 firmware platform this is built on ([zvenson/dinghy](https://github.com/zvenson/dinghy); its README is kept as
  `DINGHY.md`): Leo Kuroshita (@kurogedelic), Hügelton Instruments ([Felucca](https://github.com/hugelton/Felucca)); the changes of
  [SLOOP](https://github.com/isod89/sloop-fm1) (isod89); the SMK-37 layer by M. Geisler (genkigenki/makkuro,
  [sloop-fm1](https://github.com/genkigenki/sloop-fm1)); the TRS MIDI ring from Felucca [Salt] by ChanceTheMaker (found by keremimo); the
  update loader's screen after [Skiff](https://github.com/illuminus5/skiff) by illuminus5; storage, wiring, tests and the CI from OberVave by
  zvenson. Who made what, file by file: `LICENSING.md`.
- **The LPC voice** follows Mutable Instruments' **Plaits** by **Emilie Gillet**: its lattice filter, excitation pulse and quantisation tables
  (MIT; the notice is kept in `firmware/voice/scat_tables.h`). None of Plaits' TI word data is used.
- **The English voice** is cut from **CMU ARCTIC** (speaker rms), by **John Kominek and Alan W Black**, Language Technologies Institute,
  Carnegie Mellon University. Modified: cut into syllables and coded as LPC. Its notice: `firmware/voice/scat_kit_en.COPYING`.
- **The Mandarin voice** is cut from **THCHS-30** (speaker 8), by **Dong Wang and Xuewei Zhang**, Center for Speech and Language
  Technologies, Tsinghua University, via [OpenSLR 18](https://openslr.org/18/), listed there under Apache 2.0. Modified the same way.
- **The screen font** is Terminus by Dimitar Zhekov (SIL OFL 1.1, `assets/fonts/Terminus-LICENSE.txt`).
- **Learned from, as statistics only** (no recording, clip or lyric of theirs is in this repository): the rap rhythm chain in
  `firmware/voice/scat_flow.h` was measured from **El-P**'s acapellas; the syllable counts behind `recording/4_rap_syllables.txt` from the
  words of **El-P**, **Aesop Rock** and **MF DOOM**, which also taught us where rappers' rhymes fall. `recording/6_reading.txt` is CMU
  ARCTIC's prompt list.
- **The tools that make the voices** (in a separate repository, PhonemeTaylor-tools) use the **CMU Pronouncing Dictionary** and **OpenAI's
  Whisper**.
- **The chop** is Audiothurgist's Classic grammar and PocketDynamo's BREAK playback, and the echo follows PocketDynamo's TapeEcho, by the
  same author as this firmware.

"M-VAVE" and "FM-1" belong to their owners; this isn't made or endorsed by them.

## Licences

- PhonemeTaylor's own files (`firmware/src/phonemetaylor.c`, `firmware/voice/`, the docs and tests that say so) are
  **AGPL-3.0-or-later**: `LICENSE.AGPL`.
- Dinghy's platform files are **GPL-3.0-only** (`LICENSE`), and changes made to them here stay under it. The two licences allow combining
  (section 13 of each). File by file: `LICENSING.md`.
- The voices and other material above keep their own terms, as listed.

## If something here is yours

If you hold rights in anything in this repository and want it credited differently, changed or taken down, open an issue and it will be
done.
