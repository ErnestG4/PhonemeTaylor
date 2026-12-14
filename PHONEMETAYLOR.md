<!-- SPDX-License-Identifier: AGPL-3.0-or-later -->
# PhonemeTaylor 0.0: test build

A Speak & Spell scat machine on a stock M-VAVE FM-1 (working name: a tailor of phonemes, after Shooby Taylor, the human horn). Real recorded
syllables in Mandarin and English, coded as LPC like a Speak & Spell, sung on whatever keys you hold, walked into 2-bar phrases that rhyme,
and cut up live by Audiothurgist's Classic chop grammar, the one in PocketDynamo's BREAK.

It grew inside DemBoids as the Autoscats, and was split out on 2026-11-08 so each firmware has the flash and RAM to itself. DemBoids keeps the
birds and the bird beat; this keeps the voice, the effects and the clock. The bird beat is made of 121 of the 128 bird calls, so it stayed with the
birds; this one has a beat made of the voice itself (below).

The package is `build/phonemetaylor.fwsc`: 612,235 bytes, identity `FM-1_970` (DemBoids is `FM-1_960`, so the installer's report says which
one is on the unit), SHA-256 `e0a753aede2979ce74aea86b3deaf519a2b2f1125100f38f3ec77b2a4206137a`.
Flash: 241,836 of 581,564 bytes used, about 350 KB free for more voices and bigger kits. Its settings are its own: installing it over DemBoids,
or back, starts each from its defaults.

**Not yet on hardware.** Every test so far is in the emulator and on the host, below. Phrase numbers give different phrases from the DemBoids
scat builds: the generator now lays the rhythm before the words.

## Controls

Each key you hold sings on its note, up to 4 at once. All the notes sing the same phrase in rhythm, so a chord comes out as a choir. The phrase
is chosen by which syllables follow which in the corpus, sung with the speaker's own tone shapes, and pulled toward rhyme by POETRY. Then it's
chopped. Tempo and pitch are separate: a chop or a reversal never bends the note.

| Control | What it does |
| --- | --- |
| Keys | Sing the phrase on that note. When the transport isn't running, the first note starts the phrase from the top |
| KNOB 1 | Chop, 0 to 32: as phrased, then DJ edit, chops, rolls and micro bursts |
| KNOB 2 | Arrangement: 32 different cut-ups of the same chop |
| KNOB 3 | Gate, 0 to 20: how much of each cut sounds, from 15% to all of it |
| KNOB 4 | Tempo, 60 to 200 BPM (default 92). The phrase is laid out again to fit, and the echo follows |
| PRESETS | A new phrase: 200 to choose from |
| ALGORITHM | Wild, 0 to 20: how far the phrase strays from what usually follows. At 20 it picks any syllable |
| HOME | Hold: notes keep singing after you let go, until HOME again |
| SEQ | In KEYS, held: presses repeat the syllable, for stutters and hooks |
| PLAY | The transport: the phrase restarts at the top of the bar and keeps time whether keys are down or not, so notes join in step, and the beat plays. `RUNNING` or `FREE` on screen |
| EDIT | Steps through three sets of knobs: the chop above, the voice, the words, then back. EDIT's light is on away from the chop |
| FX | Toggles the effects page, as in DemBoids |
| OCT- / OCT+ | The octave |
| MASTER | The volume |
| MIDI in | Notes sing, velocity is loudness; pitch bend bends what's sounding, up to 2 semitones; START, STOP and CONTINUE run the transport; a MIDI clock sets the tempo and holds the phrase to it (below) |

The voice (`VOICE` on screen):

| Control | What it does |
| --- | --- |
| KNOB 1 | Tone depth, 0 to 20: 0 sings flat on the key like a robot; 20 follows the speaker's tones in full, about ±3 semitones |
| KNOB 2 | Vocal tract, -18 to +18 semitones: moves the formants and leaves the note alone. Negative means bigger and lower |
| KNOB 3 | Scatty, 0 to 20: leans the phrase toward syllables a scat singer would use, such as ba, da, du, wa and ya |
| KNOB 4 | Tuning, in semitones |
| ALGORITHM | Smooth or stepped. Stepped holds each 8 kHz sample, for the raw Speak & Spell sound |
| PRESETS | The language: MANDARIN or ENGLISH. A new phrase starts in it at the next step |

The words (`WORDS` on screen):

| Control | What it does |
| --- | --- |
| KNOB 1 | Poetry, 0 to 20 (default 14): how hard the phrase pulls toward its own sounds. 0 is the corpus's statistics alone. From 14 the rhymes are full ones; at 20 nearly every line end the scheme ties lands one |
| KNOB 2 | Flow: SCAT, the hand-written rhythm (mostly eighths, breaths near bar ends); RAP, a flow learned from acapellas (mostly sixteenths in long runs); KEYS, where your hands are the flow (below); or SPLIT, KEYS with the bottom octave running the rapper on the clock (below). A new phrase at the next step |
| KNOB 3 | Beat, 0 to 20 (default 10): the mouth beat's level; 0 is off. It plays while the transport runs |
| KNOB 4 | The beat's pattern: BOOM (boom bap), HALF (half time), BUSY (pushed kicks, sixteenth hats) or SPARSE |
| ALGORITHM | Whose words: the voice's own (the title shows the voice, as in `WORDS  ENGLISH`) or a rapper's vocabulary, when the build has one for this voice (the private build: `WORDS  EL-P`, `AESOP`, `DOOM`; below) |
| PRESETS | A new phrase, as on the chop page |

On the effects page the knobs become echo time (1 to 16 sixteenths), echo feedback, echo level, reverb level, and ALGORITHM the reverb decay.
The bottom of the screen shows `CPU`, `PEAK` and `V`: this half-second's load, its peak, and the notes sounding. Settings are saved about 2 seconds
after a change, once nothing is sounding and the transport is stopped.

## KEYS: you play the words

With FLOW on KEYS, you're the flow: each key press sings the next syllable, its consonant at natural speed, then the middle of its vowel
held steady for as long as the key is down, and the rest of the syllable (its closing consonant, its fall) sung out when the last key
comes up. A press while other keys are held moves straight on to the next syllable, legato. Chords sing together, and MIDI notes play it the
same way, with velocity and pitch bend. The beat and the transport keep going if you want them. Held vowels don't drift: in a 1.5 s hold
the sound's spectral centre stays within 1 Hz.

**Each press chooses its syllable as it lands, and when it lands decides whether it rhymes** (2026-11-11; this replaces planning a line at
its start, which couldn't answer what the hands did next). Rappers' rhymes come back at favoured distances, counted in sixteenths, whatever
the bar (see the rhyme study in the private notes). So PhonemeTaylor doesn't need to know where a bar or a line "should" end, only the
tempo:

- **Anchors.** A breath (half a beat with no key down) ends a line, and the line's last stressed syllable becomes an anchor: something later
  presses can answer. Every rhyme that lands is an anchor too, so rhymes chain. The four most recent count, for 36 sixteenths.
- **Due.** Each press measures how far it is from each anchor. The rhyme timing of the words in use says how due a rhyme is there, peaking
  at its favoured distances and fading out a sixteenth and a half either side. POETRY scales it: at 20, a press right on the strongest
  distance always rhymes; at 0, nothing does.
- **Rhyming.** A due press rhymes fully with its anchor, on a stressed syllable, drawn from what those words say most. If the anchor had
  syllables after it in its line, the next presses may carry on their vowels, for two- and three-syllable rhymes, as often as the timing's
  vowel chains say.
- **Moving on.** The first three answers in a chain of one rhyme come at full strength; from the fourth, each is due half as often, so the
  sound changes after a few lines.
- **Otherwise the words flow on,** by the words' own followers.

**The timings.** The main build has POETRY's own: answers half a bar and a bar later, less at a bar and a half and two. The rap build's
come from each rapper's acapellas, and follow the words you choose, so DOOM's voice in Aesop's words rhymes like Aesop:

| Words | Favoured distances | Avoided | Vowel chains |
| --- | --- | --- | --- |
| POETRY's own | half bar, bar | 12, 20 | some |
| EL-P | half bar, bar, bar and a half | 12, 20 | rare |
| AESOP | bar above all, three beats, also 20 | none | long |
| DOOM | bar, half bar, two bars | 20 | long |

Lines of seven presses on eighths, a breath after each (`tests/keys_rhyme_test.py`, 200 lines each, POETRY 20). Rhymes are counted by
press, measured from the last line's end:

| Words | Rhymes at 8 sixteenths | at 12 | at 16 | Vowel carried on, most |
| --- | --- | --- | --- | --- |
| ENGLISH (POETRY's own) | 60% | 8% | 57% | 17% |
| EL-P | 64% | 3% | 68% | 8% |
| AESOP | 14% | 39% | 42% | 28% |
| DOOM | 42% | 8% | 61% | 29% |

About a fifth of all presses rhyme. Each press scans the voice once in the audio interrupt: the worst block went from 5.7% to 10.3% of the
deadline in the emulator.

**On screen,** the big top line shows the syllable just sung. **While a rhyme is due, or will be within a sixteenth, it turns pink and shows
"> " and the syllable a press would answer** ("> SKAWF"), so you can see the window coming and land on it, or let it pass. Hear the
private demos `c01`–`c03` (each rap voice in KEYS, with a text file marking the rhymes).

Across all the flows, the words are fresher too: a syllable said in the last six weighs a third as much wherever words are picked (only the
same syllable: a near-homophone is a rhyme), so phrases repeat less without losing rhymes.

## SPLIT: run the rapper, tap it, and steer it

FLOW **SPLIT** (2026-12-13) turns the keyboard into a rapper's controls. The white keys are split half and half: **F3 to F4 run the
rapper**, **G4 to G5 tap**; the black keys are controls, **the flow's under the run and the rhyme vowels under the taps**. On screen the
keyboard is tinted to match (run keys pale blue, taps white, flow controls amber, vowels green); a control's name flashes on the title when
pressed, and the key lights show what's held and which vowel the rhyme is on now. OCT moves the whole layout; MIDI notes do the same things
(below the layout they run, above it they tap).

| Keys | What they do |
| --- | --- |
| White F3–F4 (run) | Hold one and the rapper raps by itself on the clock's sixteenths at that key's pitch, by the learned rap flow, the press-time rhymes choosing every syllable. Let go and it breathes. Several sing the run in harmony |
| White G4–G5 (tap) | As KEYS: a syllable a press, its vowel held while the key is down. A held tap breaks into a run and holds it; the run carries on when you let go |
| F#3 **BREATH** | End the line now: the syllable sings out, the run rests two sixteenths, the beat answers, and the line's last stressed syllable becomes something to rhyme with |
| G#3 **LAND IT** | The next syllable rhymes with the anchor most due, or the latest one, wherever it falls |
| A#3 **DOUBLE** (hold) | The run steps in thirty-seconds: about twice the syllables |
| C#4 **LAY BACK** (hold) | The run's syllables come three eighths of a sixteenth late, behind the beat |
| D#4 **SCAT** (hold) | Open scat syllables, no words and no rhymes |
| F#4 G#4 A#4 C#5 D#5 F#5 **AH EE OO OH AY EYE** | Press: the old rhymes are dropped and the next syllable starts a new rhyme on that vowel. Hold: every syllable rhymes on it, the endings free ("droid noise void boys"). Mandarin maps them to its rhyme families a, i, u, o/e, ei, ai |

In a chord, the controls act first, so a vowel or a control pressed with a key shapes that key's syllable.

- **Lines** run a bar or two, chosen at random, and breathe through the last three sixteenths before the bar line, so line ends, and the
  rhymes that answer them, fall bar to bar on the beat.
- **The beat answers**: each time the run breathes, a snare and a hat fill into the next line.
- **Rhymes** come from the same engine as KEYS, with one more rule for the run's density: an anchor answers once a window, then waits for
  its next favoured distance (otherwise two or three syllables in one window would all rhyme).
- A run's syllables can land up to one block (5.8 ms) early: the run is stepped before each block of sound, as key presses are.

A run alone, sixteen bars held, 30 seeds, POETRY 20 (`tests/run_stats.py`): about 8.3 syllables a bar; 1.4 to 2.1 rhymes a bar, mostly at sixteenths 11 and
12 of the bar (just before the breath), with El-P's and DOOM's timings also at 3 and 4 (the half bar) and Aesop's spread across the bar;
most chains of one rhyme last 1 to 3. With DOUBLE held, about 15 syllables a bar; with a vowel held, every syllable on it, varied (Aesop's
voice holding EYE: rite, vice, tried, guy, life, five...); with SCAT, no rhymes. Private demos `d01`-`d03` (each rap voice running eight
bars over the beat) and `e01`, `e02` (two bars each of a run alone, OO held, double time, lay back, scat and EYE held).

## STYLE: a ring of rhyme styles, and an LFO

The fourth page, **STYLE** (EDIT after WORDS; 2026-12-13), sets how the rhymes are timed in KEYS and SPLIT. A rhyme style is how much more
often than chance rhymes come back 8, 12, 16, 20, 24 and 32 sixteenths apart, how often vowels carry on into two- and three-syllable
rhymes, and how often a stressed syllable rhymes with the one just before it (stacking).

| Knob | What it does |
| --- | --- |
| KNOB 1 | **The style.** WORDS (the default): the words bring their own. Otherwise a point on a ring of styles, eight steps from one to the next, blending between them: `EL-P`, `EL-P>AESOP 50%`, `AESOP` ... |
| KNOB 2 | **LFO depth**, 0 to 20: a triangle sweeping around the point; at 20 it swings half the ring either way, so a cycle passes through every style |
| KNOB 3 | **LFO rate**: 1, 2, 4, 8, 16 or 32 bars a cycle, by the clock |
| ALGORITHM | **Scat to rap**, 0 to 20 (default 20, rap): toward 0 each KEYS or run syllable is a scat syllable (open, no words, no rhyme) that much more often, and the run's rhythm turns from the rap flow's sixteenths to swung eighths. The page shows `RAP`, `RAP 8` or `SCAT` beside the style. The held SCAT key still goes all the way at once |
| KNOB 4 | **Rarity**, 0 to 20: at 0 syllables come as often as the words use them, common first; turning it up fades that pull, favours what the words rarely say (up to five times at 20) and steps outside the usual followers more often. Plain talk at 0, an Aesop-style lexicon at 20. It shapes every choice, in every flow |

**The main build's ring** is three hand-made styles: POETRY's own (answers a half bar and a bar later), WIDE (a bar and more apart, not at
the half bar, few vowel chains) and STACK (vowel chains, and rhymes stacked back to back). In SPLIT, sixteen bars, 30 seeds, ENGLISH:
POETRY 1.73 rhymes a bar, 1.20 vowel chains, 0.10 stacked pairs; WIDE 1.66, 0.46, 0.05; STACK 2.46, 0.94, 1.33. **A private set's ring** is
its rappers' measured styles. Stacking, measured (`tools/rhymestack.py`): El-P's neighbouring stressed syllables share a rime less often
than chance (x0.69), Aesop's most (x1.76), DOOM's x1.39. On the merged RAPPER, the stacked pairs go 0.22 a bar at EL-P, 0.78 at AESOP,
0.36 at DOOM, and in between where blended; with the LFO at full depth over 8 bars, vowel chains rise from about 3% of syllables to 17-20%
and back as it passes the other styles.

A held vowel key still stacks on demand, whatever the style.

**Rhyme threads** (2026-12-14). Rhymes aren't one sound answered at a distance: a rapper keeps sounds going and bounces between them, with
consonants colouring the scene. Each style now has up to **two rhyme threads on Euclidean patterns** (k hits spread as evenly as can be over
n sixteenths of the phrase clock). A syllable landing on a thread's hit, or a sixteenth after it, rhymes with that thread's sound; the first
stressed syllable on a thread in a **two-bar scene** becomes its sound, and the next scene finds a new one (the second thread's scenes are a
bar later, so the two hand off). Each scene varies its pattern (one hit more half the time, a rotation of its own), since real rhymes come
back at all sorts of gaps. The second thread joins a scene as often as the style says. And a gentle **consonance** pull leans syllables
toward the onsets and endings of the scene's last few stressed syllables. A vowel key gives the first thread its sound; the screen's ">"
cue also shows a thread's hit coming. The distance-based answers (above) still answer line ends, now at absolute strength: a style that
rhymes lightly rhymes lightly.

The threads come from the study (`tools/rhymethreads.py`, `threadfit.py`): in two-bar windows of the three rappers' acapellas, against the
same syllables shuffled, sounds do bounce (a stressed vowel has already sounded 46-50% of the time, against 42-43% by chance); Aesop and DOOM
keep more full rhymes going at once than chance (1.3 and 1.7 threads, against 1.0 and 1.1), El-P at chance; loose matches (a vowel alone,
an ending consonant alone) are rarer than chance, as is strict ABAB alternation (Aesop) and ABBA nesting (El-P), while handing off in pairs
(AABB) is commoner; DOOM's threads are more evenly spaced than chance. Fitted patterns: El-P every half bar and every beat (no second
thread), Aesop and DOOM every beat and every half bar (a second thread in 35% and 59% of scenes). Calibrated by running the generated rapper
through the same measure (`tests/threads_check.py`): at POETRY 14, RAPPER's share of stressed syllables in rhymes, against chance, is x1.09
at EL-P (the real El-P x1.03), x1.51 at AESOP (x1.49) and x1.64 at DOOM (x1.75), with gap profiles as broad as theirs, and evenness on
the same side of chance as each. The main build's styles have hand-made threads: POETRY twice a bar, WIDE once a bar, STACK every beat with
a second thread. Private demos `g01`-`g04`.

**Scat to rap**, on RAPPER in SPLIT (16 bars, 30 seeds, POETRY 14): at 20, 8.4 syllables a bar and 0.73 rhymes a bar (as before); at 15,
8.1 and 0.47; at 10, 7.7 and 0.31; at 5, 7.2 and 0.13; at 0, 6.7 syllables a bar on swung eighths and no rhymes. Private demos `h01`-`h03`.

**Rarity** (`tests/rarity_test.py`, a run held 16 bars, 20 seeds): on RAPPER's own pooled words the median syllable sung goes from the
135th commonest at 0 to the 325th at 10 and the 495th at 20; the share from the 100 commonest from 43% to 30% and 23%; distinct syllables
from 779 to 1,025; rhymes stay at 1.5 to 1.7 a bar. On the main build's ENGLISH: the 116th, 219th and 390th; 47%, 36%, 27%. The words a
voice speaks by default (RAPPER's own) are already the three rappers' pooled, so RARITY is what moves them between plain and rare.

## Poetry

The 2-bar phrase is a tree: two bars, each bar's two halves, each half's two beats. At every level the second half answers the first:

- **Rhyme.** The last syllable of a half bar rhymes with the last of the half bar it answers, as the phrase's scheme says: couplets (AABB, half
  bar to half bar), crossed (ABAB, bar to bar) or chained (every line end on one rhyme). Couplets come up twice as often as the other two.
- **Assonance.** Bar 2's syllables take the vowels of bar 1's at the same places, which makes multisyllable rhymes.
- **Alliteration and sibilance.** Within a bar, half bars and beats echo each other's opening consonants or hiss (s, sh, z, x, ch and so on).
  Each phrase draws its own mix.
- **Internal rhymes,** from POETRY 8, always on at 20. A line is a half bar, and its middle beat (the syllable around its second beat) rhymes
  with the line before's end, so the rhyme carries across the phrase. A line end the scheme leaves open rhymes with its own middle beat
  instead: a rhyme inside one line.
- **Rhymes on stressed syllables.** A syllable usually said without stress (in English, one said unstressed more often than stressed; in
  Mandarin, one mostly in the neutral tone, like de or le) rhymes only by vowel, since rhyming "the" with "a" doesn't sound like rhyme. Line
  ends and middle beats lean to strong syllables.

Each tie is a roll, likelier the higher the poetry and the bigger the level. When none of the syllables that usually follow can keep a tie, the
whole kit is searched, the way a rapper bends a line to land it. A rhyme that lands also takes its partner's tone in Mandarin, or its stress in English.

**Full rhyme from 14 up.** Below 14 a rhyme may be slant: the same vowel and the same kind of close (in English "it" with "ik"). From 14 it must
be full: the same vowel and every sound after it ("or" with "four", Mandarin finals exactly). Two more things switch on there and grow toward 20:
the syllable before a rhyme takes the vowel of the syllable before its partner, for two-syllable rhymes, and a line end that a later one will
answer leans to a rime with others to rhyme with, as a rapper ends a line on a word that has rhymes to come.

Rhymes come from each syllable's sound, labelled by `tools/scatkit.py`: Mandarin's rhyme families are the thirteen groups (十三辙) of northern
folk verse, which Chinese rap still rhymes on, and its full rhymes are its finals; English families are the vowel and the kind of closing
consonant, and its full rhymes the vowel and the exact sounds after it. Mandarin's kit has 36 rimes in 13 families; English has 348 in 95.

Over 300 phrases at POETRY 20: half bars 2 and 4 end on a full rhyme with an earlier line end 91% of the time in English and 93% in Mandarin
(scat flow; 3% and 5% are crossed schemes' open lines). With either flow, a line's middle beat full-rhymes its own line's end 55 to 63% of
the time (1 to 5% at POETRY 0), and the line before's end 41 to 56%. Line ends fall on weak syllables 1% of the time in English (37% at POETRY 0).
About 85% of a phrase's syllables are different ones (89 to 93% before internal rhymes): more shared sounds is the price of more rhyme. At
POETRY 14 it's about 57 to 71% full end rhymes and 30 to 40% internal.

## Flow

FLOW RAP draws the rhythm one sixteenth at a time: whether a syllable starts there depends on what the last four sixteenths did, with
chances learned from a private study set of one artist's acapellas (`tools/flowlearn.py` and `tools/flowstats.py`; the 16 chances are in
`firmware/voice/scat_flow.h`). Only rhythm statistics came out of the study: no audio, no words. A syllable lasts until the next one starts, up
to a quarter note, and anything longer is a breath.

How it was learned, without transcripts: syllables are found as peaks of voiced energy in the vowel band, after de Jong and Wempe's speech-rate
method, and each one's onset is the strongest attack before its vowel. Each track's tempo comes from a comb over the onset-strength envelope,
refined to a thousandth of a BPM by how well the syllables line up on the sixteenths. Tested on PhonemeTaylor's own renders at known tempos,
it found 87, 92 and 100 BPM within 0.03, put the grid within 16 ms of the truth, and its counts per sixteenth correlated 0.94 to 0.97 with the
phrases' real steps. It finds about 88% of syllables on the right sixteenth; most of the rest land one sixteenth off, where a long consonant
moves the vowel.

Of the 13 acapellas, 5 hold one grid from start to finish (84 to 94 BPM); the other 8 don't settle on the method's grid, perhaps swung, double
time or not on a fixed tempo, and were left out. In those 5, compared with the hand-written rhythm:

| | SCAT flow | RAP flow, generated | The acapellas, as detected |
| --- | --- | --- | --- |
| Syllables a bar | 8.2 | 9.4 | 10.2 (about 9 after the detector's bias, measured on renders) |
| Gaps of one sixteenth | 37% | 63% | 65% |
| Gaps of two | 44% | 25% | 26% |
| Rests, on average | 3.4 sixteenths | 5.6 | 5.1 |

Which sixteenth of the beat is the beat itself can't be told from these acapellas alone (their onsets spread almost evenly across all four),
so the chain is about texture: runs, clusters and breaths, not where in the bar they fall. POETRY works the same over either flow: at 20, 88%
of Mandarin and 86% of English half bars 2 and 4 land full rhymes with the rap flow.

## Line melody

English-style kits (English, RAP) carry their voice's intonation besides its stressed and unstressed syllable shapes, measured by
`tools/scattune.py` from the aligned syllables: how pitch moves across a breath line, and how a line's last syllable bends. PhonemeTaylor
lays the first over each half-bar line and the second on each line's last syllable, scaled by TONE like the rest. Mandarin's rows are its
tones, so it keeps those. The two voices differ the way you'd expect: ARCTIC's reader starts a line 2 semitones high and drifts 3.4 below,
with a 3-semitone fall on the last syllable (read speech); the acapellas stay within half a semitone across a line and fall about one
semitone on its last syllable (rap's level drive). Hear `demos/tune/t01` (TONE 20), `t03` (the default, 14) and `t02` (TONE 0).

Open syllables (no closing consonant) end once their vowel falls 12 dB below its peak, so "goo" doesn't trail into "goouuhh"; closing
consonants are quieter than vowels by nature, so closed syllables keep their ends. Each English-style syllable keeps its level but only a third of its measured glide: with the full glide on every syllable, rap sounded like
Mandarin (your ear, 2026-11-08). A tone language moves pitch inside each syllable; rap mostly steps it between syllables.

## The mouth beat

The drums are made of the voice's own sounds, picked from the kit whenever the language changes, so each voice has its own kit:

- **Kick:** a b, d or g syllable (a rounded vowel if there is one: bu, boo), sung on a pitch falling from 110 to 45 Hz and low-passed, over a
  hum that falls with it, the way a beatboxer's kick is lips and throat. About 90% of its energy is under 150 Hz.
- **Snare:** the noise of a ch, t or k: only the consonant's own unvoiced frames, since its first frames are the tail of whatever came before.
  Centred around 2.2 to 3.4 kHz.
- **Hat:** the brightest noise frame of an s, cut short. Around 2.7 to 3.7 kHz.

They play on the phrase clock's sixteenths, so the beat stays straight while the chop cuts the phrase, and they go into the effects with the
voice. Four patterns; a level knob. In the emulator: the beat alone costs about 2% more of the deadline, and the busiest case (BUSY at full
level, four notes, rap flow, switching language mid-beat) peaked at 7.1%, with nothing at full scale.

## Vocabularies: whose words

A voice and a vocabulary are separate. The **voice** is the kit: which syllables there are and how they sound. The **vocabulary** is who is
talking: which syllables a rapper uses, how often, and which follows which. Every rapper has their own. Until now each voice spoke only its
own corpus's habits. The English voice talked like ARCTIC's sentences read aloud.

`tools/scatvocab.py` learns a vocabulary from lyrics, as plain text with one line per bar or breath, or from Whisper's transcripts. It lays
the vocabulary over any English voice:

1. Every word goes through CMUdict into syllables.
2. Each syllable maps onto the voice's own: the same syllable if the voice has it, else the nearest by rhyme first, then by onset, so rhymes
   survive the mapping. A word's consonants can often go either side ("ever": e-ver or ev-er), and voices cut by different labellers split
   them differently. So each word takes the split the voice has most of.
3. From the mapped syllables: each syllable's six most common next syllables, which replace the voice's own followers (blended with 15% of
   the voice's, so a rarely seen syllable doesn't always lead to the same one), and how often each is said, which weighs the rhyme search
   in place of the voice's corpus order. What the rapper says most weighs up to nine times what they never say.

POETRY works exactly as before on top. Only the choice among syllables that keep the ties changes.

**Measured on three rappers' lyrics**, all through Whisper:

- **El-P:** Eat My Garbage, tracks 2–14: 805 lines, 9,848 syllables.
- **Aesop Rock:** the None Shall Pass acapellas less "Coffee", which has a guest: 661 lines, 11,208 syllables.
- **MF DOOM:** 14 acapellas listed in `doom/use.json` in the study folder: 800 lines, 7,965 syllables. Eight poor fan separations and two
  tracks with other rappers' verses are left out; two with a muted beat under them are high-passed and gated (`tools/acaclean.py`).

Whisper loops in places ("ever" 422 times, "knock" 444). Runs of four or more identical words or lines keep two. Over 300 phrases of rap
flow, "pairs" means neighbouring syllables that a rapper's lyrics also have. This is measured on the lyrics each vocabulary learned from, so
it shows direction, not a held-out score. The cross-check is the point: each vocabulary moves toward its own rapper and not the others.

| Voice | POETRY | Words | El-P pairs | Aesop pairs | DOOM pairs | Full rhyme at line ends |
| --- | --- | --- | --- | --- | --- | --- |
| ENGLISH (ARCTIC) | 0 | own | 31% | 30% | 24% | 2% |
| ENGLISH | 0 | EL-P | 77% | 36% | 30% | 3% |
| ENGLISH | 0 | AESOP | 39% | 77% | 31% | 4% |
| ENGLISH | 0 | DOOM | 36% | 35% | 75% | 2% |
| ENGLISH | 20 | own | 12% | 12% | 11% | 82% |
| ENGLISH | 20 | DOOM | 15% | 15% | 31% | 81% |
| RAP (El-P's voice) | 0 | AESOP | 38% | 79% | 27% | 5% |
| RAP | 0 | DOOM | 38% | 32% | 76% | 4% |
| RAP | 20 | DOOM | 16% | 13% | 29% | 84% |

So El-P's voice can speak in Aesop's words or DOOM's. On the ARCTIC voice, 79% of El-P's syllables, and 75% each of Aesop's and DOOM's,
are ones that voice has; on El-P's voice, 94% of his own and 80–81% of theirs. The rest go to the nearest rhyme. The commonest gaps on the
ARCTIC voice are what read sentences never say: fuck, live, shit, here, yeah, that's, ain't.

**Vocabularies are private unless their writer says otherwise.** Lyrics are their writer's, so a vocabulary is only in a private build (below).
Yours goes in the shareable build only if you want it there.

## Playing with others: MIDI clock

Send PhonemeTaylor a MIDI clock, over USB or the TRS jack, and it follows. That works with a drum machine, a DAW or a friend's groovebox.

- **The tempo** is the clock's, to a tenth of a BPM. The screen shows it with **EXT**, as in `RUNNING  123.7 BPM EXT`. The phrase is laid out
  again, and the echo retimed, when the tempo moves by 1.5 BPM or more. A clock's jitter never rebuilds it.
- **The phrase's sixteenths are held to the clock,** not just its tempo. Every sixth pulse is a sixteenth, and the phrase clock moves half
  way to it each time. In the emulator the lock stayed within 0.25 ms at 100 BPM and 0.8 ms at 123.7 BPM. A sudden 10% tempo jump was out by
  14 ms for one sixteenth, then back in.
- **Where the bar starts:** after MIDI START, the next pulse is the downbeat, as the MIDI spec has it. If the clock is already running with
  no START (many drum machines send clock all the time), pressing PLAY makes the next pulse the downbeat. Press it on the one. STOP stops the
  transport; CONTINUE runs it on.
- **When the clock stops** for half a second, PhonemeTaylor goes back to its own tempo, the one on the CHOP page's tempo knob. That knob still
  sets it while a clock is coming in, for afterwards.

It follows and doesn't lead: it sends no clock of its own yet.

## The voices

**English** has no tones, so its two contours are the speaker's stressed and unstressed syllables, about a semitone apart. TONE depth scales them the
same way. English also has thousands of syllables (2,276 in this corpus), so the kit holds the 895 that fit in about 110 KB: the most common,
plus the scat-friendly ones (doo, bee, wah, yoo, bop and so on), which get a boost to make the cut. They cover 88% of the syllables in the
corpus. (Inside DemBoids it had room for only 351, 73%.)

**Consonants, 2026-11-08.** Your first listen to the RAP voice: the vowels come through, the consonants don't ("cha" heard as "ya"). With
Whisper as the listener, 40 ARCTIC sentences run through the codec scored:

| | Words wrong |
| --- | --- |
| The recording | 1.2% |
| The recording at 8 kHz | 3.5% |
| The codec as it was | 10.9% |
| Unvoiced frames with all ten reflection coefficients | 2.9% |
| ... at 100 frames a second | 2.4% |
| ... with the recording itself wherever a frame is unvoiced | 1.8% |

The loss was one choice taken from TI's coding: unvoiced frames kept four coefficients to save bits. Here every frame takes six bytes
anyway and the firmware already reads all ten, so all three kits are now coded with ten, at no cost on the FM-1, and the floor below which
a frame counts as silence is a third of what it was. More frames a second or sampled consonants would gain a little more, at a cost in
flash; not done. Hear it in `docs/scat/kit_tour_english_consonants.wav`: one syllable for each of 14 onsets (ch, sh, s, t, k...), each as
recorded, then as coded. The voice is
[CMU ARCTIC](http://festvox.org/cmu_arctic/)'s rms, a US male at 95 Hz, recorded for speech synthesis. Its syllables, stress and phone timings come
from the labels that ship with it, through `tools/scatarctic.py`. Expect real-word fragments: a phrase can come out as "his face is the first uh
am right now down to doo".

**Where the Mandarin voice comes from:** speaker 8 of [THCHS-30](https://openslr.org/18/), a Mandarin corpus recorded at Tsinghua University in 2002, with
a 140 Hz median pitch. A small aligner trained on just that speaker found where each syllable and its consonant start. Every one of the 394 syllables
in the corpus is in the kit, coded as LPC frames in Plaits' layout: 40 frames a second, 10 reflection coefficients, the TI-style coding tables.
That comes to 21 KB of frames and about 31 KB with everything else. The tones were measured from the same speaker, and they come out as Mandarin's
should: tone 1 high and flat, tone 2 rising, tone 3 low, tone 4 falling. The aligner never saw the tone labels, so that's a check that its cuts are right.

Listen first, in the main project's `docs/scat/`:
- `kit_tour_recorded_then_lpc.wav` and `kit_tour_recorded_then_lpc_english.wav`: the most common syllables, each first as recorded, then as the kit
  codes it. This answers whether the codec keeps the syllables recognizable.
- `demos/`: 13 Mandarin and 11 English (`en…`) renders, from the phrase as spoken through chop 30, a choir chord, and vocal tract changes
  (rendered before POETRY, by the DemBoids scat code). `PHRASES.txt` lists what each one sings.
- `demos/poetry/`: the same seeds at POETRY 0 and 20 in both languages, plain and through chop 6, rendered by this firmware's code. `PHRASES.txt`
  prints the phrases with each syllable's rime number: the same number is a full rhyme.
- `demos/flow/`: the same seeds at POETRY 20 with the SCAT and the RAP flow, in both languages, plus the rap flow with a bigger vocal tract and
  through chop 6. `PHRASES.txt` prints them.
- `demos/beat/`: the mouth beat under both voices and flows, and alone (`b05`, `b06`).
- `firmware/`: from the emulator, `phonemetaylor_mouth_beat_alone.wav`, `phonemetaylor_mouth_beat_busy_chord_then_mandarin.wav` (the
  language switches at about 5 s, and the drums change with it), `phonemetaylor_english_rapflow_chord.wav` (four English notes, FLOW RAP, POETRY 20, transport running),
  `phonemetaylor_english_poetry20_chord.wav` (four English notes, POETRY 20, transport running) and
  `phonemetaylor_mandarin_default.wav` (one note, the defaults). The older `scat_…` and `english_…` files there are from the DemBoids scat builds.

**The next voices:** a folder of one artist's acapellas is set aside for private study only: never shipped, never in a kit that leaves the
house. Only the acapellas are used. What's to learn from them is the patterns: where the syllables sit on the grid, how dense and how long the
rhymes run, so the phrase generator can work from a real flow instead of my hand-written rhythm and rates.

## Flashing from Windows

Your teardown notes' rule comes first: **no flashing without a fresh full-flash backup.** Do these in order.

### 1. Give the FM-1 back to Windows

It's currently shared with WSL. In an Administrator PowerShell:

```powershell
usbipd detach --busid 5-4     # only if it's attached; an error here is fine
usbipd unbind --busid 5-4
```

Replug it. The bus ID can change, so check `usbipd list` first. The FM-1 should show up as Windows audio and MIDI again.

### 2. Back up the whole flash

This uses [MvaveFM1Unbricker](https://github.com/Quixotic7/MvaveFM1Unbricker), a third-party tool, MIT licensed and unofficial. Read its
safety rules and `UNBRICK-GUIDE.md` first. It needs Python 3.9 or newer, an Administrator PowerShell, and a data cable plugged straight into
the PC with no hub.

```powershell
git clone https://github.com/Quixotic7/MvaveFM1Unbricker
cd MvaveFM1Unbricker
py fm1_unbrick.py setup
py fm1_unbrick.py softkey            # for stock or Felucca-family firmware; type UBOOT when asked
py fm1_unbrick.py backup C:\FM1-backup
```

- `softkey` puts the FM-1 in ROM boot, where it appears as a USB disk called `WL82 UBOOT1.00`. **If Windows offers to format that disk, click
  Cancel.** If `softkey` doesn't work, its README lists other ways in, such as holding OCT-, OCT+ and HOME for 5 s, then power on while holding OCT-.
- `backup` reads all 1 MiB twice. Keep the result somewhere safe, and not only on the PC you're flashing from.
- Power-cycle the FM-1 afterwards to return to normal.

Also download the official `FM-1.fwsc` (V15) from <https://www.m-vave.com/product?id=fm-1>. It's your way back to stock.

**A limit worth knowing first:** the Unbricker's README documents restoring firmware from a `.fwsc`, not writing a full `.bin` dump back. So the
backup protects your data, but getting songs and settings back from it may take manual work. If there's anything on the unit you care about,
read that guide before going further.

### 3. Install PhonemeTaylor

The build is inside WSL, and Windows can reach it at
`\\wsl.localhost\<your distro>\home\combust\mvave\fm1\firmware\phonemetaylor-fw`. From a PowerShell in that folder, or a copy of it:

```powershell
py -m pip install mido python-rtmidi
py tools\fm1_install.py --info
py tools\fm1_install.py build\phonemetaylor.fwsc
```

`--info` is only a read: it reports what the FM-1 is running. The install then asks you to confirm, and at the end it checks that the FM-1 reports
`FM-1_970`. If it refuses because of a different update loader, stop and tell me rather than reaching for `--force`.

### 4. If something goes wrong

| What you see | What to do |
| --- | --- |
| A red `PHONEMETAYLOR CRASH` screen | Photograph the three numbers: they say exactly where. It reboots after 8 s |
| It won't start, or crashes at boot | Hold **OCT-** while switching on: `PHONEMETAYLOR USB RESCUE`, audio off. Install again, or install `FM-1.fwsc` |
| The install was cut off | Replug and run the install again: it finishes the write |
| Rescue won't come up | ROM boot, as in step 2, then `py fm1_unbrick.py restore FM-1.fwsc` (it backs up first and writes only the firmware region) |
| Back to stock | `py tools\fm1_install.py FM-1.fwsc`, or the Unbricker's `restore` |

The mask-ROM boot mode can't be erased, which is your recovery floor. A settings sector may still differ after going back to stock; I haven't tested
how stock firmware treats what PhonemeTaylor leaves at `0xFC000`.

## What's been tested

In the emulator with `FM1_STRICT=1` at 360 MHz, and on the host:

| Test | Result |
| --- | --- |
| Boot, the three pages, the FX page, the transport, HOME hold | Work, and the screen follows. Hold keeps singing with the keys up, stops when HOME is pressed again |
| One note alone | 4.1% worst block of the 5.8 ms deadline |
| Four English notes at POETRY 20, transport running | 5.6% worst block, nothing at full scale |
| Settings across a restart | Kept: language, poetry and tempo came back after an emulated power cycle |
| Dinghy's host tests against this package | All pass, including simulated install and resume, and refusing wrong packages |
| Scat code under AddressSanitizer and UBSan | 450 phrases (both languages; poetry 0, 7, 14, 17 and 20; wild and scatty at both ends and the defaults) and a 4-note render, clean |
| Building a phrase, the slowest case (rap flow, POETRY 20, phrases changed in a row under a chord) | 8.7 ms at most with English's kit before internal rhymes; 11.8 ms with internal rhymes and a 933-syllable kit. The sound never noticed (6.6% worst block) |
| The mouth beat | Alone 5.2% worst block, silent after stop; BUSY at full level under four notes with a language switch mid-beat 7.1%, nothing at full scale; 16 renders (both voices, every pattern, with and without notes) clean under the sanitizers |
| Internal rhymes and stressed-syllable rhymes | 301 phrases and renders under the sanitizers, clean; Dinghy's tests pass; the beat and a chord in the emulator at 7.1% worst block |
| The rap build (2026-11-11) | Main and rap voice sets under the sanitizers: 720 phrases (every voice, every word choice and one out of range, POETRY 0, 14 and 20, every flow), KEYS lines and beat renders on all three rap voices, clean. Emulator: DOOM's voice, rap flow, the beat, a chord, words switched twice and the voice switched mid-phrase: 6.6% worst block, builds up to 18.6 ms, nothing at full scale. Dinghy's tests pass |
| Vocabularies, with MF DOOM's (2026-11-11) | 675 phrases (three voices, POETRY 0, 14 and 20, every flow, all four word choices and one out of range) and KEYS lines with DOOM on both English voices under the sanitizers, clean. Private build in the emulator, ENGLISH voice with DOOM's words, POETRY 20, rap flow, a three-note chord, eight new phrases: 6.6% worst block, builds up to 17.5 ms, nothing at full scale, `WORDS  DOOM` on screen. Private image 482,520 of 581,564 bytes |
| Vocabularies, with Aesop Rock's (2026-11-11) | 720 phrases (three voices, POETRY 0, 14 and 20, every flow, each word choice and one out of range) and KEYS lines with AESOP on both English voices under the sanitizers, clean. Private build in the emulator, ENGLISH voice, POETRY 20, rap flow, a three-note chord, eight new phrases: 6.6% worst block, phrase builds up to 18.3 ms, `WORDS  AESOP` on screen. With AESOP, 3 samples reached full scale at one moment (three voices on one loud syllable, through the effects); own words and EL-P peaked at 0.34–0.36 on the same script |
| Vocabularies | 675 phrases (three voices, POETRY 0, 14 and 20, every flow, with and without EL-P) and KEYS lines on both English voices under the sanitizers, clean. The private build in the emulator: ENGLISH voice with EL-P's words at POETRY 20, rap flow, a chord, eight new phrases in a row: 6.6% worst block, phrase builds up to 17.7 ms, nothing at full scale, `WORDS  EL-P` on screen. Shareable build: unchanged apart from the code (no vocabulary in it) |
| MIDI clock | Into the TRS jack in the emulator. 100 BPM after START: worst lock error 11 frames (0.25 ms). 123.7 BPM (pulses rounded to the ms) with PLAY pressed and START later: 36 frames (0.8 ms), tempo read as 123.7. A jump from 100 to 110 BPM under rap flow and a held note: 14 ms for the sixteenth of the jump, then back in; the phrase rebuilt for the new tempo; back to its own 92 BPM half a second after the clock stopped. 5.2% worst block. Dinghy's host MIDI test, with its 96 BPM clock and START/STOP, passes |
| Scat to rap (2026-12-14) | 72 sequences (SCAT/RAP 0, 7, 13 and 20; every voice of the main and merged sets; runs, controls, taps; a style LFO) under the sanitizers, clean. At 20 the syllables and rhymes are exactly as before. Emulator: the STYLE page at RAP 8 on RAPPER, 11.9% worst block. Dinghy's tests pass |
| Rhyme threads (2026-12-14) | 558 sequences (all three voice sets, style points and LFOs, POETRY 0, 14 and 20, rarity, runs, controls, taps, chords) and phrases under the sanitizers, clean. Emulator: RAPPER at DOOM with OO and land it over a run, 12.1% worst block; main build, STACK, 9.0%. Dinghy's tests and the MIDI clock lock pass |
| RARITY (2026-12-13) | 144 phrases and key sequences (RARITY 0, 7 and 20, every voice in the main and merged sets, two word choices, runs, controls, taps, a style LFO) under the sanitizers, clean. Emulator: the STYLE page at AESOP with RARE 15 on RAPPER, 10.6% worst block. RARITY 0 sings exactly as before. Dinghy's tests pass |
| STYLE, the ring and its LFO (2026-12-13) | 162 sequences (every voice set, style points from WORDS to past the end, LFO depths 0 to 20 and rates 1 to 32 bars, runs, controls and taps) under the sanitizers, clean. Emulator: the STYLE page on RAPPER (EL-P>AESOP 50%, LFO 20 over 4 bars) at 10.5% worst block; main build, STACK with LFO 10, 8.9%. Dinghy's tests and the MIDI clock lock pass |
| RAPPER, the merged voice (2026-12-13) | 171 phrases and SPLIT control sequences on RAPPER, ENGLISH and MANDARIN in the merged set, every word choice, under the sanitizers, clean. In SPLIT, sixteen bars, 30 seeds, POETRY 20: own words 1.35 rhymes a bar and 0.75 vowel chains; EL-P's 1.91 and 0.18; AESOP's 1.52 and 1.25; DOOM's 1.43 and 1.22. Emulator: RAPPER in SPLIT with every control and a change of words: 11.0% worst block, nothing at full scale |
| SPLIT's controls (2026-12-13) | 240 control sequences (every control alone, in chords with run and tap keys, vowels pressed and held, both voice sets and Mandarin, POETRY 0 and 20, beat on and off) under the sanitizers, clean. Emulator, rap build, DOOM's voice over the beat: OO held, breath, land it, double time, lay back and scat in turn over a held run: 9.3% worst block, nothing at full scale, the tinted keyboard and "OO" on screen; main build, ENGLISH: 9.0%. Dinghy's tests pass |
| SPLIT (2026-12-13) | 360 run-and-tap sequences (run held, taps over runs, chords of run keys, every voice and word choice, POETRY 0, 14 and 20, beat on and off) under the sanitizers, clean. Emulator: rap build, DOOM's voice, run key held ten seconds with two taps over it, the transport and beat on: 9.6% worst block, nothing at full scale, FLOW SPLIT on screen; main build, ENGLISH: 11.1%. Dinghy's tests and the MIDI clock lock pass |
| KEYS, press-time rhymes (2026-11-11) | 180 key sequences (steady eighths, fast sixteenths, chords; every voice and word choice; POETRY 0, 8, 14 and 20) under the sanitizers on both voice sets, clean. Emulator, rap build, DOOM's voice in KEYS over four lines: 10.3% worst block, nothing at full scale, the pink cue on screen 150 ms before each due press; main build, ENGLISH: 9.4%. Dinghy's tests pass |
| KEYS lines (before press-time rhymes) | Three lines and a SEQ repeat in the emulator: 4.7% worst block, nothing at full scale, the next syllable on screen, line plans up to 16.9 ms in the main loop between presses; 30 key sequences under the sanitizers, clean |
| FLOW KEYS | Eight presses and a held chord in the emulator, 5.1% worst block, nothing at full scale, silence (but the effects' tail) after the last key; 20 key sequences (both voices, quick presses, long holds, chords) clean under the sanitizers |
| FLOW RAP | The WORDS page shows and switches it; four English notes over the transport, 5.6% worst block, nothing at full scale; 450 more phrases under the sanitizers, clean |
| The kits after adding rhyme labels | Frames, followers, contours and the shared tables byte-identical to the kits you heard; only the syllable rows gained their labels |
| Scat's pitch (in DemBoids, same code) | On the key: with tone depth at 0, within 0.2 semitones. Tone and tract changes leave it there |
| Scat's chop against Audiothurgist's grammar (same code) | Identical on all 1,056 knob and arrangement settings, for the 32-step phrase |

## Not tested, or not done

- **Not on hardware yet.** The scat machine itself ran on your FM-1 inside DemBoids; this firmware hasn't.
- **POETRY hasn't been heard yet,** nor English. Mandarin had: "sooooo great".
- **The beat's patterns are fixed** (four), and it has no swing or fills yet.
- **MIDI clock hasn't met real gear.** USB-MIDI from a DAW sends pulses in 1 ms frames, so expect up to a millisecond of jitter there. It
  doesn't send clock, so it can follow but not lead.
- **Scat is still rough in places.** Syllables are cut from connected read speech, so some carry a trace of their neighbours. A held note
  freezes the vowel's middle. Neutral-tone syllables are short. "Scatty" is my guess at which syllables scat well, and it's yours to correct.

## Your voice

`RECORDING.md` says what to record at the good mic, with sheets in `recording/`: every consonant before every vowel and every ending,
chanted to a click; rhyme families; raps of your choice with their lyrics; and optionally ARCTIC's reading list. A clean single voice, a click
with a known tempo, and the words are what make the consonants crisp and let PhonemeTaylor learn rhyme schemes from where they fall in the bar.

## A private build

There are two builds. The **main build** (`./build.sh`, `build/phonemetaylor.fwsc`) has MANDARIN and ENGLISH, and is the one meant for
release one day (see Licences). A **private build** replaces both with a voice set from a folder outside this tree:
`PT_PRIVATE_KIT=<folder> PT_PRIVATE_NAME=<name> ./build.sh` reads `scat_private_languages.h` (the voices, numbered) and
`scat_private_kits.h` (their kits, names, which are tonal, and the vocabularies, as `SCAT_PRIVATE_VOCABS`) from that folder, and writes
`build/phonemetaylor-<name>-private.fwsc`. Never share a `-private` package.

**The merged rapper build** (`PT_PRIVATE_KIT=<study>/kit/merged PT_PRIVATE_NAME=rapper`, 2026-12-13): **RAPPER**, one voice made from
all three rappers' acapellas, beside the public ENGLISH and MANDARIN (a private set may include those: the build adds the public voices'
folder to its include path). `tools/voicemerge.py` evens the three out before pooling: their vocal tracts turned out the same length
within about 1% (median formants of 14 shared vowels), so the stretch is tiny; the real differences were recording colour (an equaliser,
up to 6 dB) and loudness (Aesop +2.4 dB, DOOM -1.3 dB). `scatkit.py` then took the best take of each syllable from the pooled 27,805,
whoever said it: 1,391 syllables (Aesop 647, El-P 528, DOOM 216), 315 exact rimes, 160 KB. On the WORDS page RAPPER speaks its own pooled
words (rhyme timing: the three averaged) or any one rapper's, which also brings that rapper's timing; each rapper's words land 90-95% on
RAPPER's own syllables. 506,836 of 581,564 bytes. A phrase build (on a phrase change, in the main loop) takes up to 29 ms with this bigger
voice.

**The rap build** (`PT_PRIVATE_NAME=rap`, the study folder's `kit/`): three voices, each cut from one rapper's acapellas, **EL-P**, **AESOP**
and **DOOM** on the VOICE page, each about 110 KB and nearly 1,000 syllables with its own line melody (Aesop's level with a small fall at the
end, DOOM's drifting down and falling 2.5 semitones on a line's last syllable). On the WORDS page each voice speaks its own words, or either
other rapper's: DOOM's voice in El-P's words, and so on. 571,788 of 581,564 bytes. The vocabularies on the ENGLISH voice measured above are in
no build now (ENGLISH is in the main build, which has no rapper in it); the older `phonemetaylor-private.fwsc` (bea9bedb) still has them.

The tools behind it work for any recordings with words, and are what your recordings will go through:

1. `tools/scatwords.py` transcribes with Whisper, locally, with word times (or use your lyrics).
2. `tools/scatchunks.py` cuts long takes into chunks of up to 10 s at the gaps between words.
3. `tools/scatforce.py` is an English forced aligner, started from CMU ARCTIC's phone labels, that adapts to a new voice in a few passes and
   pins every phone. On a voice it never trained on: vowel starts 86% within 20 ms of hand labels, 98% within 50 ms. On the acapellas it
   aligned 9,796 syllables, three times what the earlier rough cutter (`tools/scatwordalign.py`) kept.
4. `scatkit.py --prefix RAP` codes the kit; `tools/rhymegrid.py`, `rhymewords.py`, `flowlearn.py` and `flowstats.py` learn rhyme and flow.
5. `tools/scatvocab.py KIT.json CMUDICT OUT.h REPORT.json --name NAME --kit PREFIX LYRICS...` learns a vocabulary from lyrics. Its report
   lists the rapper's syllables the voice lacks, with example words, and the words CMUdict doesn't know. `--sheet` writes a recording
   sheet of the rapper's commonest syllables (`recording/4_rap_syllables.txt` came from El-P's, Aesop Rock's and MF DOOM's together).

For a consenting voice, the same steps make a kit that can be shared.

## Rebuilding

```sh
JIELI_TOOLCHAIN=~/.jieli/toolchain AC79_SDK=~/fw-AC79_AIoT_SDK PYTHON=<a Python with Pillow and fontTools> ./build.sh
```

The kits are generated in three steps from the main project's `tools/`, run with `python3 -I` because they read downloaded audio:
1. `scatalign.py DATA SPEAKER aligned.json`: trains on the speaker and finds the syllables. About 40 minutes for 1,000 sentences.
2. `scatkit.py aligned.json DATA firmware/voice/scat_kit_zh.h kit.json --lang zh --tables firmware/voice/scat_tables.h`: picks the best token of each
   syllable, codes it, labels its rhyme, and measures the tones and transitions. For English, `scatarctic.py VOICE_DIR aligned.json` replaces
   step 1, then `scatkit.py aligned.json none firmware/voice/scat_kit_en.h kit.json --lang en --budget 33000`.
3. `scatlpc.py` holds the codec, and `scat_tables.py` holds Plaits' tables.

`firmware/voice/scat_host.c` runs the scat code on a computer: it writes raw 44.1 kHz audio, or with `phrase` prints a phrase with its rhyme labels.

**Rerunning the checks** (2026-11-12). The Python steps use any Python with numpy, scipy, soundfile and Pillow (fmexplorer's, with `-I`).
The voice tools keep their data out of /tmp, in `~/.cache/phonemetaylor/`: CMUdict, CMU ARCTIC rms and bdl, and the forced aligner
(`force_arctic2.npz`; `force_rms.npz` is the rms-only one for checking on bdl).

```sh
# host renderers: the main voice set, and the rap set from the private folder (add -g -fsanitize=address,undefined for the sanitizers)
cc -O1 -Ifirmware/voice -Ifirmware/gen -o scat_host firmware/voice/scat_host.c firmware/voice/scat.c
cc -O1 -Ifirmware/voice -Ifirmware/gen -DSCAT_PRIVATE_KIT=1 -I../vocals/study/kit -o scat_host_rap firmware/voice/scat_host.c firmware/voice/scat.c
# builds: the main one last, so build/ holds its binaries
PT_PRIVATE_KIT=../vocals/study/kit PT_PRIVATE_NAME=rap ./build.sh && ./build.sh && sh tests/run_tests.sh
python3 -I tests/keys_rhyme_test.py ./scat_host_rap 2 0 20          # KEYS: where rhymes land (voice 2, its own words, POETRY 20)
python3 -I tests/keys_rime_runs.py ./scat_host_rap 0                # KEYS: how long one rhyme sound runs
python3 -I tests/clock_test.py build/phonemetaylor.fwsc build/phonemetaylor.elf 100   # MIDI clock lock in the emulator
python3 -I tests/run_stats.py ./scat_host_rap 0 14          # SPLIT: a run held 16 bars (PT_VOCAB, PT_STYLE, PT_RARITY, PT_RAP to vary it)
python3 -I tests/controls_test.py ./scat_host_rap 0         # SPLIT's controls, each with a run
python3 -I tests/lfo_test.py ./scat_host_rap "1,20,8"       # the STYLE LFO over 16 bars
python3 -I tests/rarity_test.py ./scat_host_rap 0           # RARITY 0, 10 and 20
python3 -I tests/threads_check.py ./scat_host_rap 0 KIT.json 14   # rhyme threads, measured as tools/rhymethreads.py measures a rapper
python3 -I tests/emu_bench.py PACKAGE ELF NAME "KEYS SCRIPT" MS [RAM VARIABLES]        # any emulator run (EMU_OUT: where to write)
```

## Licences

Shared freely, with every credit given (see `README.md`). If you hold rights in anything here and want it changed or taken down, open an issue.

- **PhonemeTaylor's own code** (`firmware/src/phonemetaylor.c`, `firmware/voice/`) is AGPL-3.0-or-later (`LICENSE.AGPL`). The echo follows
  the design of PocketDynamo's `TapeEcho`, by the same author.
- **The platform underneath** is Dinghy's, GPL-3.0-only (`LICENSE`), and keeps its notices; changes made to its files here stay under it.
  The two are combined under section 13 of each licence.
- **JieLi SDK files** go into the package at build time and are Apache-2.0, kept with their notice.
- **The Mandarin voice** comes from THCHS-30 (Dong Wang and Xuewei Zhang, Tsinghua University), whose OpenSLR page lists Apache 2.0 and
  also calls it "totally free to academic users". The speaker is a real person. It's shared with credit, and will be swapped for a
  consenting voice, or taken down, if asked. The kit is generated, so swapping voices means rerunning the tools on new recordings.
- **The English voice** is CMU ARCTIC rms: "free for use for any purpose (commercial or otherwise)", provided CMU's copyright notice and
  conditions are kept, modifications are clearly marked, and the original authors' names stay. That's permissive data inside an AGPL project,
  which is fine as long as the notice goes with it: it's kept as `firmware/voice/scat_kit_en.COPYING`. The kit is a modification: the
  recordings are cut into syllables and coded as LPC.
- **Plaits' LPC tables and excitation pulse** (Emilie Gillet, MIT) are inside `firmware/voice/scat_tables.h`, with their notice kept there.
  That's permissive code inside an AGPL project, which is allowed as long as the notice stays. None of Plaits' TI word data is used.
- **The acapellas** studied (El-P, Aesop Rock, MF DOOM) are other people's records: private listening and analysis only. No clip of them,
  no kit coded from them and no vocabulary learned from their lyrics is in this repository; only statistics (`scat_flow.h`'s rhythm
  chain, the syllable counts behind `recording/4_rap_syllables.txt`) and the rhyme timings described here.
