#pragma once

// Voice pool: fixed-size polyphony for noise bursts and crackle grains.
// All voices render additively into a stereo bus. No allocation on the audio
// thread; stealing picks the voice closest to its end.

#include <cmath>
#include <algorithm>
#include "PRNG.h"
#include "Scheduler.h"
#include "Sample.h"

namespace sosorry
{
struct VoiceSpec
{
  EEventType type = EEventType::Noise;
  double duration = 0.1;  // seconds
  float gain = 0.25f;     // linear
  float pan = 0.0f;       // -1..1
  float cutoff = 8000.0f; // Hz, noise lowpass
  int noiseType = 0;      // 0 white, 1 pink, 2 brown
  int shape = 0;          // crackle: 0 exp, 1 lin, 2 tri
  // sample playback
  const SampleData* sample = nullptr;
  double rate = 1.0;      // source frames per output sample (resample * pitch)
  bool reverse = false;
  double startFrac = 0.0; // 0..1 random-start position within the sample
  double endFrac = 1.0;   // region end (forward stop / reverse stop)
  // tone playback
  int toneWave = 0;       // 0 sine, 1 tri, 2 saw, 3 square, 4 pulse(25%)
  double freq = 440.0;    // Hz
  bool hardEdge = false;  // true = hard gate (clicks), false = 2ms/5ms fades
};

class Voice
{
public:
  bool active = false;

  void Trigger(const VoiceSpec& spec, double sr, uint64_t noiseSeed)
  {
    mSpec = spec;
    mRNG.Seed(noiseSeed);
    mSr = sr;
    mPos = 0.0;
    mStep = 1.0;
    mSrcPos = 0.0;
    mPhase = 0.0;
    if (spec.type == EEventType::Sample)
    {
      if (!spec.sample || !spec.sample->Valid()) { active = false; return; }
      const double last = spec.sample->nFrames - 1;
      const double rate = std::max(spec.rate, 1e-6);
      const double a = std::min(std::max(std::min(spec.startFrac, spec.endFrac), 0.0), 1.0);
      const double b = std::min(std::max(std::max(spec.startFrac, spec.endFrac), 0.0), 1.0);
      if (spec.reverse)
      {
        // Reverse playback must start at the end of the selected region and
        // walk back to its start. Starting from (1 - a) can jump outside the
        // region whenever the selected span is not the tail of the sample.
        mSrcPos = last * b;
        mDurSamples = last * (b - a) / rate;
        mStep = -rate;
      }
      else
      {
        mSrcPos = last * a;
        mDurSamples = last * (b - a) / rate;
        mStep = rate;
      }
      mDurSamples = std::max(mDurSamples, 8.0);
    }
    else
    {
      mDurSamples = std::max(spec.duration * sr, 8.0);
    }
    mAttackSamples = std::min(0.002 * sr, mDurSamples * 0.2);
    mReleaseSamples = std::min(0.005 * sr, mDurSamples * 0.2);
    const double theta = (spec.pan + 1.0) * 0.25 * 3.14159265358979;
    mPanL = static_cast<float>(std::cos(theta));
    mPanR = static_cast<float>(std::sin(theta));
    mLpCoeff = static_cast<float>(1.0 - std::exp(-2.0 * 3.14159265358979 * spec.cutoff / sr));
    mLp = 0.0f;
    mPink[0] = mPink[1] = mPink[2] = 0.0f;
    mBrown = 0.0f;
    active = true;
  }

  double Remaining() const { return active ? (mDurSamples - mPos) : 1e18; }

  bool References(const SampleData* p) const
  {
    return active && mSpec.type == EEventType::Sample && mSpec.sample == p;
  }

  void Render(float* L, float* R, int nFrames)
  {
    if (!active) return;
    for (int s = 0; s < nFrames; s++)
    {
      if (mPos >= mDurSamples) { active = false; break; }
      const double t = mPos / mDurSamples;

      float srcL, srcR;
      if (mSpec.type == EEventType::Sample)
      {
        // linear interpolation; shared by host-rate resampling and pitch shift
        const SampleData* d = mSpec.sample;
        const double last = d->nFrames - 1;
        const double pos = std::min(std::max(mSrcPos, 0.0), last);
        const int i0 = static_cast<int>(pos);
        const int i1 = std::min(i0 + 1, d->nFrames - 1);
        const float frac = static_cast<float>(pos - i0);
        srcL = d->ch[0][i0] + (d->ch[0][i1] - d->ch[0][i0]) * frac;
        if (d->nChannels > 1)
          srcR = d->ch[1][i0] + (d->ch[1][i1] - d->ch[1][i0]) * frac;
        else
          srcR = srcL;
        // click-free edges: 2 ms attack, 5 ms release
        float env = static_cast<float>(std::min(mPos / mAttackSamples, 1.0));
        env *= static_cast<float>(std::min((mDurSamples - mPos) / mReleaseSamples, 1.0));
        srcL *= env;
        srcR *= env;
        mSrcPos += mStep;
      }
      else if (mSpec.type == EEventType::Tone)
      {
        // naive oscillators: aliasing at high frequencies is part of the
        // glitch aesthetic; sine stays clean for test-tone pulses
        const double p = mPhase - std::floor(mPhase);
        float src;
        switch (mSpec.toneWave)
        {
          case 1:  src = static_cast<float>(4.0 * std::abs(p - 0.5) - 1.0); break; // tri
          case 2:  src = static_cast<float>(2.0 * p - 1.0); break;                 // saw
          case 3:  src = p < 0.5 ? 1.f : -1.f; break;                              // square
          case 4:  src = p < 0.25 ? 1.f : -1.f; break;                             // pulse 25%
          default: src = static_cast<float>(std::sin(2.0 * 3.14159265358979 * p)); break;
        }
        float env = 1.f;
        if (!mSpec.hardEdge)
        {
          env = static_cast<float>(std::min(mPos / mAttackSamples, 1.0));
          env *= static_cast<float>(std::min((mDurSamples - mPos) / mReleaseSamples, 1.0));
        }
        srcL = srcR = src * env;
        mPhase += mSpec.freq / mSr;
      }
      else if (mSpec.type == EEventType::Noise)
      {
        const float white = static_cast<float>(mRNG.Uniform() * 2.0 - 1.0);
        float raw;
        switch (mSpec.noiseType)
        {
          case 1: // pink (Paul Kellet economy filter)
            mPink[0] = 0.99765f * mPink[0] + white * 0.0990460f;
            mPink[1] = 0.96300f * mPink[1] + white * 0.2965164f;
            mPink[2] = 0.57000f * mPink[2] + white * 1.0526913f;
            raw = (mPink[0] + mPink[1] + mPink[2] + white * 0.1848f) * 0.2f;
            break;
          case 2: // brown (leaky integrator)
            mBrown = (mBrown + 0.02f * white) / 1.02f;
            raw = mBrown * 3.5f;
            break;
          default:
            raw = white;
        }
        mLp += mLpCoeff * (raw - mLp);
        float src = mLp;
        // envelope: 2ms attack, raised-cosine fade over the last 30%
        float env = static_cast<float>(std::min(mPos / mAttackSamples, 1.0));
        if (t > 0.7)
        {
          const double f = (t - 0.7) / 0.3;
          env *= static_cast<float>(0.5 + 0.5 * std::cos(f * 3.14159265358979));
        }
        srcL = srcR = src * env;
      }
      else // Crackle
      {
        const float white = static_cast<float>(mRNG.Uniform() * 2.0 - 1.0);
        float env;
        switch (mSpec.shape)
        {
          case 1: env = static_cast<float>(1.0 - t); break;
          case 2: env = static_cast<float>(1.0 - std::abs(2.0 * t - 1.0)); break;
          default: env = static_cast<float>(std::exp(-6.0 * t));
        }
        srcL = srcR = white * env;
      }

      L[s] += srcL * mSpec.gain * mPanL;
      R[s] += srcR * mSpec.gain * mPanR;
      mPos += 1.0;
    }
    if (mPos >= mDurSamples) active = false;
  }

private:
  VoiceSpec mSpec;
  PRNG mRNG; // per-voice stream: segmentation-independent noise
  double mPos = 0.0;
  double mDurSamples = 0.0;
  double mAttackSamples = 1.0;
  double mReleaseSamples = 1.0;
  double mSrcPos = 0.0; // sample playback position in source frames
  double mStep = 1.0;   // source frames per output sample (negative = reverse)
  double mPhase = 0.0;  // tone oscillator phase in cycles
  double mSr = 48000.0; // host rate, captured at trigger
  float mPanL = 0.707f, mPanR = 0.707f;
  float mLpCoeff = 1.0f, mLp = 0.0f;
  float mPink[3] = {0, 0, 0};
  float mBrown = 0.0f;
};

class VoicePool
{
public:
  static constexpr int kMaxVoices = 8;

  void Reset()
  {
    for (auto& v : mVoices) v.active = false;
  }

  void Trigger(const VoiceSpec& spec, double sr, int maxActive, uint64_t noiseSeed)
  {
    int freeSlot = -1;
    int activeCount = 0;
    int stealSlot = 0;
    double minRemaining = 1e18;
    for (int i = 0; i < kMaxVoices; i++)
    {
      if (!mVoices[i].active) { if (freeSlot < 0) freeSlot = i; }
      else
      {
        activeCount++;
        if (mVoices[i].Remaining() < minRemaining)
        {
          minRemaining = mVoices[i].Remaining();
          stealSlot = i;
        }
      }
    }
    const int slot = (activeCount < maxActive && freeSlot >= 0) ? freeSlot : stealSlot;
    mVoices[slot].Trigger(spec, sr, noiseSeed);
  }

  void Render(float* L, float* R, int nFrames)
  {
    for (auto& v : mVoices) v.Render(L, R, nFrames);
  }

  int ActiveCount() const
  {
    int n = 0;
    for (const auto& v : mVoices) if (v.active) n++;
    return n;
  }

  bool IsSampleInUse(const SampleData* p) const
  {
    for (const auto& v : mVoices) if (v.References(p)) return true;
    return false;
  }

  bool IsPoolInUse(const SamplePool* pool) const
  {
    if (!pool) return false;
    for (const auto& e : pool->entries)
      if (IsSampleInUse(e.data.get())) return true;
    return false;
  }

private:
  Voice mVoices[kMaxVoices];
};
} // namespace sosorry
