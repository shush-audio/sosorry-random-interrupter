#pragma once

// File decoding for user samples. UI / main thread only -- never call from
// ProcessBlock. Returns a heap SampleData* (caller owns) or nullptr on failure.
// Supports WAV (via dr_wav: PCM 8/16/24/32, float32, extensible) and
// uncompressed AIFF / AIFC ('NONE' / 'sowt').

#include "Sample.h"
#include <cstddef>

namespace sosorry
{
// Max user sample length kept in memory / state (seconds).
constexpr double kMaxUserSampleSeconds = 60.0;

SampleData* DecodeAudioFile(const char* path);
SampleData* DecodeWaveMemory(const void* bytes, std::size_t length);
} // namespace sosorry
