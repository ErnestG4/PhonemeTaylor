<!-- SPDX-License-Identifier: AGPL-3.0-or-later -->
# Recording your voice for PhonemeTaylor

What to record at the good mic, in order of how much each helps. The sheets are in `recording/` (made by `tools/scatdrills.py`, and
sheet 4 by `tools/scatvocab.py`).

## Before you record: your lyrics

Your lyrics are useful now, before any recording: plain text, one line per bar if you can, any songs you'd rap. From them
`tools/scatvocab.py` makes **your vocabulary**, so the voices already here talk in your words (see PHONEMETAYLOR.md, Vocabularies). It also
makes a sheet like sheet 4 below from your own syllables instead of other rappers', which is a better guide to what your kit needs.

## The setup

- **One voice, dry.** Mono, 48 kHz, 24-bit WAV. No reverb, compression, EQ, autotune or doubles: the codec needs one clean voice, and
  every effect can go back on later.
- **The same place every time:** the same distance (about a hand's width, with a pop filter), the same room, the same gain. Peaks around
  -6 dBFS; quiet is fine, clipping isn't.
- **A click in your headphones, not in the recording,** and write down the tempo. A two-bar count-in before you start. That's what lets the
  tools know where every bar and beat is, which the acapellas couldn't give us.
- **Export each take from the start of bar 1** of the session, count-in included, so time zero is a downbeat. With the tempo, every
  syllable's place in the bar is then known exactly.
- **Name the files** after the sheet and part (`1_syllables_a.wav`, `rap_songname_90bpm.wav`), and keep a text file of the words beside
  each rap.

## 1. Syllables (`1_syllables.txt`, about 5 minutes)

Every consonant before every vowel, then the clusters (st, str, pl...), chanted eight to a bar on eighth notes at 90 BPM. This is the part
that fixes the consonants: the kit gets each one clean, in a known place, from its own example. Plain and clear, the same each time; don't
perform it.

## 2. Endings (`2_endings.txt`, about 4 minutes)

The same, with every closing sound (bap, bat, back...). Land the ends: the t of "bat" is the rhyme.

## 3. Rhymes (`3_rhymes.txt`, about 3 minutes)

Families of real words that rhyme fully. Read each line as a bar, or freestyle with them. Either way the kit gets every common full rhyme
in your voice.

## 4. Rap syllables (`4_rap_syllables.txt`, about 4 minutes)

The 384 syllables El-P, Aesop Rock and MF DOOM use most between them, which make up 73% of everything they say, most used first. Each is a
one-syllable word, or spelled out with the word it comes from (`ver(never)` is the ver of never). Chant them like sheet 1. This is the gap
the drills leave: they cover every consonant and every ending, but not these syllables whole, the way rap actually says them. Only counts
came from their lyrics, no audio. Once your lyrics are in, your own version replaces it.

## 5. Raps (as many as you like)

Anything you know: your own, or anyone's. Acapella, to the click, with the lyrics in a text file, one line per bar if you can. A spread
helps: slow and fast, a triplet flow, dense internal rhymes, some multisyllable rhymes. These are what PhonemeTaylor learns its rhyme
schemes and flows from, so the more of your own style, the more it sounds like you.

## 6. Reading (`6_reading.txt`, optional, about 30 minutes for set A)

CMU ARCTIC's sentences, chosen to cover every sound of English. Plain reading. It gives the aligner your voice in every context, which
makes the cuts more exact. A few blocks of 50 are already a big help.

## What happens to it

`tools/scatchunks.py` cuts the takes at the gaps between words, `tools/scatforce.py` aligns every phone after a few passes adapting to your
voice, `tools/scatkit.py` codes the kit, the raps teach the rhyme and flow statistics, and your lyrics become your vocabulary. Your recordings are yours: nothing leaves the machine, and whether a kit of your voice is ever shared, and on
what terms, is your call when the time comes.
