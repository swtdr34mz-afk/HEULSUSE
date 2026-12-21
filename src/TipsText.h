/* the tooltips' lines (one short line each, the panel's printed names as keys) */
#pragma once
#include "SwtdHelp.h"

static const swtd::TipText kTips[] = {
    { "DARKNESS", "Pulls the whole tape down in pitch, up to three octaves. No markings. You'll know." },
    { "CONTEXT", "How long the tape takes to come up to speed, and how unsteady it runs." },
    { "WAITING", "The swell: how slowly each note arrives." },
    { "LINGER", "How long a note fades after the key. All the way up: the tape replays and the note stays." },
    { "CLOUDING", "Closes a lowpass over everything." },
    { "STRESS", "The resonance of CLOUDING." },
    { "WEIGHT", "Opens a highpass: takes the weight away." },
    { "FOCUS", "The resonance of WEIGHT." },
    { "LOOMING", "The level. Pull it towards you for a swell." },
    { "ALTITUDE", "Octave down / up. Both at once: back to the middle." },
    { "PARADIGM", "Press, then a key: that key's preset (C3 to B4 hold all of them)." },
    { "OMEN", "Lights with what is sounding. Flickers when a sixth note pushes the oldest out." },
    { "LABEL", "The preset. Click left or right half: previous / next. Right-click: the list." },
};
