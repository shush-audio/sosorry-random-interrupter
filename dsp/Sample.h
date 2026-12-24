#pragma once

// Sample data shared between UI (decode) and audio (playback) threads.
// Ownership protocol (lock-free, no free() on the audio thread):
//   UI decodes -> pushes SampleData* to the "to audio" queue.
//   Audio adopts it, retires the previous pointer, and once no active voice
//   references a retired pointer, pushes it to the "to UI" queue.
//   UI OnIdle pops the "to UI" queue and deletes.
// The builtin sample is a static singleton and is never freed.

#include <vector>
#include <cstdint>
#include <memory>
#include <string>
#include "BuiltinSample.h"

namespace sosorry
{
struct SampleData
{
  std::vector<float> ch[2]; // deinterleaved; mono lives in ch[0]
  int nChannels = 1;
  double sampleRate = 48000.0;
  int nFrames = 0;

  bool Valid() const { return nFrames > 8 && sampleRate > 0.0; }
};

// Immutable playback pool snapshot shared with the audio thread.
// Entries reference refcounted sample data; regions are per-entry playback
// bounds (fractions of the source). The UI rebuilds a snapshot on any edit
// and hands it over lock-free; the audio thread retires old snapshots once
// no voice references any of their entries.
struct SamplePool
{
  struct Entry
  {
    std::shared_ptr<SampleData> data;
    double a = 0.0; // region start fraction
    double b = 1.0; // region end fraction
    std::string name;
  };
  std::vector<Entry> entries;

  bool Empty() const { return entries.empty(); }
  int Size() const { return static_cast<int>(entries.size()); }
};

// Convert the compiled-in 16-bit PCM tag to float. Call off the audio thread
// (plugin constructor); the result is a process-wide immutable singleton.
inline const SampleData* GetBuiltinSample()
{
  static const SampleData* builtin = [] {
    SampleData* s = new SampleData();
    s->nChannels = kBuiltinChannels;
    s->sampleRate = kBuiltinSampleRate;
    s->nFrames = kBuiltinFrames;
    for (int c = 0; c < kBuiltinChannels; c++)
    {
      s->ch[c].resize(kBuiltinFrames);
      for (int i = 0; i < kBuiltinFrames; i++)
        s->ch[c][i] = kBuiltinSamplePCM[i * kBuiltinChannels + c] * (1.0f / 32768.0f);
    }
    return static_cast<const SampleData*>(s);
  }();
  return builtin;
}
} // namespace sosorry