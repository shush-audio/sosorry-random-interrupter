#pragma once

// Random event scheduler. Sample-accurate: events carry an offset inside the
// current block. Three timing modes share one seeded PRNG:
//   FREE    - next gap uniform in [min, max]
//   SYNC    - host tempo grid, each grid point fires with probability p
//   POISSON - exponential inter-arrival times (mean 1/density), optional clustering

#include <cmath>
#include <algorithm>
#include "PRNG.h"

namespace sosorry
{
enum class ETriggerMode { Free = 0, Sync, Poisson };
enum class EEventType { Noise = 0, Crackle, Sample, Tone };

struct TriggerEvent
{
  EEventType type;
  int offset;       // sample offset within the block
  double time;      // absolute sample time
};

struct TransportInfo
{
  double bpm = 120.0;
  double ppqPos = 0.0;      // in quarter notes
  bool running = false;
};

struct SchedulerSettings
{
  ETriggerMode mode = ETriggerMode::Free;
  double intervalMin = 0.12;   // seconds
  double intervalMax = 2.4;    // seconds
  double gridBeats = 0.5;      // 1/8 note
  double prob = 0.35;          // SYNC trigger probability
  double density = 1.5;        // POISSON events per second
  double cluster = 0.4;        // POISSON clustering amount 0..1
  double cooldown = 0.08;      // seconds
  double weights[4] = {40.0, 15.0, 45.0, 0.0};
  bool typeEnabled[4] = {true, true, true, true};
};

class Scheduler
{
public:
  static constexpr int kMaxEventsPerBlock = 64;

  void Reset()
  {
    mNextTime = 0.0;
    mLastEventTime = -1e18;
    mLastSyncBeat = -1e18;
    mLastPPQ = -1e18;
  }

  void Generate(double blockStart, int nFrames, double sr,
                const SchedulerSettings& s, const TransportInfo& t,
                PRNG& rng, TriggerEvent* out, int maxOut, int& nOut)
  {
    nOut = 0;
    const double blockEnd = blockStart + nFrames;

    if (s.mode == ETriggerMode::Sync && t.running && t.bpm > 0.0)
    {
      // Derive grid boundaries from the host PPQ position each block, so loops
      // and seeks stay aligned without accumulated state.
      const double samplesPerBeat = 60.0 / t.bpm * sr;
      const double grid = std::max(s.gridBeats, 1.0 / 96.0);

      // detect backward seeks / loops and restart grid tracking
      if (t.ppqPos < mLastPPQ - 1e-6)
        mLastSyncBeat = -1e18;
      mLastPPQ = t.ppqPos;

      double nextBeat = std::ceil(t.ppqPos / grid) * grid;
      // a boundary already fired (possibly at the very end of the previous
      // block due to float rounding) must not fire again
      if (nextBeat <= mLastSyncBeat + 1e-9)
        nextBeat = mLastSyncBeat + grid;

      while (nOut < maxOut)
      {
        const double offset = (nextBeat - t.ppqPos) * samplesPerBeat;
        if (offset >= nFrames) break;
        if (rng.Uniform() < s.prob)
          TryEmit(blockStart + std::max(offset, 0.0), blockStart, s, sr, rng, out, maxOut, nOut);
        mLastSyncBeat = nextBeat; // consumed whether fired, skipped or rolled out
        nextBeat += grid;
      }
      mNextTime = blockEnd; // keep free-run state sane when switching modes
      return;
    }

    // FREE / POISSON, plus SYNC fallback when the transport is stopped:
    // free-run at the grid period using the last known tempo.
    double fixedInterval = -1.0;
    if (s.mode == ETriggerMode::Sync)
    {
      const double bpm = t.bpm > 0.0 ? t.bpm : 120.0;
      fixedInterval = s.gridBeats * 60.0 / bpm;
    }

    if (mNextTime < blockStart)
      mNextTime = blockStart;

    while (mNextTime < blockEnd && nOut < maxOut)
    {
      bool fire = true;
      if (s.mode == ETriggerMode::Sync)
        fire = rng.Uniform() < s.prob;
      if (fire)
        TryEmit(mNextTime, blockStart, s, sr, rng, out, maxOut, nOut);

      double gap;
      if (fixedInterval > 0.0)
        gap = fixedInterval;
      else if (s.mode == ETriggerMode::Poisson)
      {
        gap = rng.Exponential(std::max(s.density, 0.01));
        // clustering: with probability `cluster`, the next gap collapses to a
        // short burst interval, producing natural-looking event clusters
        if (rng.Uniform() < s.cluster)
          gap *= 0.1;
      }
      else
        gap = rng.Range(std::min(s.intervalMin, s.intervalMax), std::max(s.intervalMin, s.intervalMax));

      mNextTime += std::max(gap, 1.0 / sr) * sr;
    }
  }

private:
  bool TryEmit(double time, double blockStart, const SchedulerSettings& s, double sr,
               PRNG& rng, TriggerEvent* out, int maxOut, int& nOut)
  {
    if (nOut >= maxOut) return false;
    if (time - mLastEventTime < s.cooldown * sr) return false;

    double sum = 0.0;
    for (int i = 0; i < 4; i++)
      if (s.typeEnabled[i]) sum += std::max(s.weights[i], 0.0);
    if (sum <= 0.0) return false;

    double r = rng.Uniform() * sum;
    int type = 0;
    for (int i = 0; i < 4; i++)
    {
      if (!s.typeEnabled[i]) continue;
      r -= std::max(s.weights[i], 0.0);
      if (r <= 0.0) { type = i; break; }
      type = i;
    }

    out[nOut].type = static_cast<EEventType>(type);
    out[nOut].time = time;
    out[nOut].offset = static_cast<int>(time - blockStart);
    nOut++;
    mLastEventTime = time;
    return true;
  }

private:
  double mNextTime = 0.0;
  double mLastEventTime = -1e18;
  double mLastSyncBeat = -1e18;
  double mLastPPQ = -1e18;
};
} // namespace sosorry