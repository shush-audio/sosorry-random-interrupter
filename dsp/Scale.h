#pragma once

// Scale / note-list pure functions for the TONE source.
// Masks are 12-bit, bit i = semitone i above the root.

#include <cmath>

namespace sosorry
{
enum EScalePreset
{
  kScaleChromatic = 0, kScaleMajor, kScaleMinor, kScalePentaMaj, kScalePentaMin,
  kScaleBlues, kScaleWholeTone, kScaleHirajoshi, kScaleCustom, kNumScalePresets
};

inline int ScalePresetMask(int preset)
{
  switch (preset)
  {
    case kScaleChromatic:  return 0xFFF;
    case kScaleMajor:      return (1<<0)|(1<<2)|(1<<4)|(1<<5)|(1<<7)|(1<<9)|(1<<11);
    case kScaleMinor:      return (1<<0)|(1<<2)|(1<<3)|(1<<5)|(1<<7)|(1<<8)|(1<<10);
    case kScalePentaMaj:   return (1<<0)|(1<<2)|(1<<4)|(1<<7)|(1<<9);
    case kScalePentaMin:   return (1<<0)|(1<<3)|(1<<5)|(1<<7)|(1<<10);
    case kScaleBlues:      return (1<<0)|(1<<3)|(1<<5)|(1<<6)|(1<<7)|(1<<10);
    case kScaleWholeTone:  return (1<<0)|(1<<2)|(1<<4)|(1<<6)|(1<<8)|(1<<10);
    case kScaleHirajoshi:  return (1<<0)|(1<<2)|(1<<3)|(1<<7)|(1<<8);
    default:               return -1; // custom: use the stored mask
  }
}

// Enumerate MIDI notes of (mask, root) inside [octLo, octHi] (C4 = 60).
// Empty mask falls back to the root alone so the source never goes dead.
// Returns the note count written to out (capped at maxOut).
inline int BuildNoteList(int mask, int root, int octLo, int octHi, int* out, int maxOut)
{
  if (octLo > octHi) { int t = octLo; octLo = octHi; octHi = t; }
  if (octLo < 0) octLo = 0;
  if (octHi > 8) octHi = 8;
  root = ((root % 12) + 12) % 12;
  if ((mask & 0xFFF) == 0) mask = 1; // root-only fallback
  int n = 0;
  for (int oct = octLo; oct <= octHi && n < maxOut; oct++)
    for (int i = 0; i < 12 && n < maxOut; i++)
      if (mask & (1 << i))
        out[n++] = 12 * (oct + 1) + ((root + i) % 12);
  return n;
}

inline double NoteToFreq(int midiNote)
{
  return 440.0 * std::pow(2.0, (midiNote - 69) / 12.0);
}
} // namespace sosorry