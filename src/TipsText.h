/* the tooltips' lines (one short line each, the panel's printed names as keys) */
#pragma once
#include "SwtdHelp.h"

static const swtd::TipText kTips[] = {
    { "SINK", "Pulls the whole tape down in pitch, up to three octaves. No markings. You'll know. Right-click any control: MIDI Learn." },
    { "WOBBLE", "How unsteady the tape runs, and how each note comes up to speed. At zero it runs true." },
    { "ARRIVE", "The swell: how slowly each note arrives." },
    { "STAY", "How long a note fades after the key. All the way up: the note stays." },
    { "REVERB", "From a small room to a cathedral at night. Far up, an octave shimmers above it." },
    { "CHORUS", "Six slow voices around the note. Wide." },
    { "DST", "Distortion with an octave below, every key through its own: chords grow thick instead of muddy." },
    { "DROWN", "What you just played comes back backwards and an octave down, until it swallows the note." },
    { "CLOSER", "The swell, by hand. Pull it towards you: louder." },
    { "GAIN", "Drives the sound hotter: warmer, thicker, dirtier, about as loud. Every key on its own, so low chords stay clean." },
    { "VOL", "The volume that goes out. In the middle: as it is. All the way up: as loud as it gets without breaking." },
    { "OCTAVE", "Octave down / up. Both at once: back to the middle." },
    { "MOOD", "The next instrument. Or hold it and play a key: C to B are the 12 instruments, in any octave. Right-click: MIDI Learn." },
    { "DEEP", "For chords down low: one clean bass, crowded low notes open up above it, the chord is tuned pure. From C3 up nothing changes much, from C4 up nothing at all. Right-click: MIDI Learn." },
    { "PULSE", "The lamp. Lights with what is sounding. Flickers when a thirteenth note pushes the oldest out." },
    { "WINDOW", "The preset, written on the glass. Click the left or right half: previous / next. Right-click: the list." },
};
