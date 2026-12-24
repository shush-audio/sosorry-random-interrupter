// SoSorry DSP core tests (no iPlug dependency).
// Acceptance for M1: same seed => bit-identical event sequence and audio.

#include <cstdio>
#include <cmath>
#include <vector>
#include <cstring>
#include "dsp/PRNG.h"
#include "dsp/Scheduler.h"
#include "dsp/Voices.h"
#include "dsp/Scale.h"

using namespace sosorry;

static int gFailures = 0;
#define CHECK(cond, msg) do { if (!(cond)) { printf("FAIL: %s\n", msg); gFailures++; } else { printf("ok: %s\n", msg); } } while (0)

struct RunResult
{
  std::vector<TriggerEvent> events;
  std::vector<float> audio;
};

// Simulate FREE mode for `seconds`, rendering noise voices with fixed specs.
// Two streams like the plugin: rng schedules, rng2 draws voice params/noise.
static RunResult Simulate(uint64_t seed, double seconds, SchedulerSettings s, int blockSize = 512)
{
  const double sr = 48000.0;
  PRNG rng, rng2;
  rng.Seed(seed);
  rng2.Seed(seed ^ 0x5053524E44564F53ULL);
  Scheduler sched;
  sched.Reset();
  VoicePool pool;
  RunResult r;
  TransportInfo t;

  const int totalFrames = static_cast<int>(seconds * sr);
  for (int start = 0; start < totalFrames; start += blockSize)
  {
    const int n = std::min(blockSize, totalFrames - start);
    TriggerEvent evs[Scheduler::kMaxEventsPerBlock];
    int nEv = 0;
    sched.Generate(start, n, sr, s, t, rng, evs, Scheduler::kMaxEventsPerBlock, nEv);
    for (int i = 0; i < nEv; i++) r.events.push_back(evs[i]);

    std::vector<float> L(n, 0.f), R(n, 0.f);
    int prev = 0;
    for (int e = 0; e < nEv; e++)
    {
      const int off = std::min(std::max(evs[e].offset, 0), n);
      if (off > prev) pool.Render(L.data() + prev, R.data() + prev, off - prev);
      VoiceSpec spec;
      spec.type = evs[e].type;
      spec.duration = rng2.Range(0.03, 0.4);
      spec.gain = static_cast<float>(rng2.Range(0.05, 0.5));
      spec.pan = static_cast<float>(rng2.Range(-1.0, 1.0));
      spec.cutoff = static_cast<float>(rng2.Range(200.0, 8000.0));
      spec.noiseType = rng2.Int(3);
      spec.shape = rng2.Int(3);
      pool.Trigger(spec, sr, 4, rng2.Next());
      prev = off;
    }
    if (prev < n) pool.Render(L.data() + prev, R.data() + prev, n - prev);
    // continuous interleaved stream, independent of block layout
    for (int s = 0; s < n; s++)
    {
      r.audio.push_back(L[s]);
      r.audio.push_back(R[s]);
    }
  }
  return r;
}

int main()
{
  SchedulerSettings s;
  s.mode = ETriggerMode::Free;
  s.intervalMin = 0.05;
  s.intervalMax = 0.5;
  s.cooldown = 0.0;

  // 1. determinism: same seed twice
  RunResult a = Simulate(48291, 10.0, s);
  RunResult b = Simulate(48291, 10.0, s);
  CHECK(a.events.size() == b.events.size() && a.events.size() > 10, "determinism: event count > 10 and equal");
  bool sameEvents = a.events.size() == b.events.size();
  for (size_t i = 0; sameEvents && i < a.events.size(); i++)
    sameEvents = (a.events[i].time == b.events[i].time) && (a.events[i].type == b.events[i].type);
  CHECK(sameEvents, "determinism: event times/types identical");
  CHECK(a.audio.size() == b.audio.size() && memcmp(a.audio.data(), b.audio.data(), a.audio.size() * sizeof(float)) == 0,
        "determinism: rendered audio bit-identical");

  // 2. different seed => different sequence
  RunResult c = Simulate(12345, 10.0, s);
  bool diff = c.events.size() != a.events.size();
  for (size_t i = 0; !diff && i < std::min(a.events.size(), c.events.size()); i++)
    diff = a.events[i].time != c.events[i].time;
  CHECK(diff, "different seed produces different events");

  // 3. block-size independence (absolute-time scheduling)
  RunResult d = Simulate(48291, 10.0, s, 128);
  bool sameEventsD = d.events.size() == a.events.size();
  for (size_t i = 0; sameEventsD && i < a.events.size(); i++)
    sameEventsD = a.events[i].time == d.events[i].time;
  CHECK(sameEventsD, "block-size independence: same event times at 128 vs 512");
  CHECK(d.audio.size() == a.audio.size() && memcmp(d.audio.data(), a.audio.data(), a.audio.size() * sizeof(float)) == 0,
        "block-size independence: audio bit-identical at 128 vs 512");

  // 4. poisson density sanity (clustering raises effective rate; wide bounds)
  SchedulerSettings ps;
  ps.mode = ETriggerMode::Poisson;
  ps.density = 5.0;
  ps.cluster = 0.0;
  ps.cooldown = 0.0;
  RunResult p = Simulate(777, 60.0, ps);
  const double expected = 5.0 * 60.0;
  CHECK(p.events.size() > expected * 0.7 && p.events.size() < expected * 1.3,
        "poisson: event count within 30% of density*T");

  // 5. SYNC grid alignment at 120 bpm, 1/8 grid, prob 100%
  {
    const double sr = 48000.0, bpm = 120.0, grid = 0.5;
    PRNG rng; rng.Seed(42);
    Scheduler sched; sched.Reset();
    SchedulerSettings ss;
    ss.mode = ETriggerMode::Sync;
    ss.gridBeats = grid;
    ss.prob = 1.0;
    ss.cooldown = 0.0;
    TransportInfo t; t.bpm = bpm; t.running = true;
    const double gridSec = grid * 60.0 / bpm; // 0.25 s
    int nEvents = 0; bool aligned = true;
    const int blockSize = 512, total = 480000; // 10 s
    for (int start = 0; start < total; start += blockSize)
    {
      t.ppqPos = start / sr * bpm / 60.0;
      TriggerEvent evs[64]; int nEv = 0;
      sched.Generate(start, blockSize, sr, ss, t, rng, evs, 64, nEv);
      for (int i = 0; i < nEv; i++)
      {
        nEvents++;
        const double periods = evs[i].time / sr / gridSec;
        if (std::abs(periods - std::round(periods)) > 1.0 / sr / gridSec) aligned = false;
      }
    }
    // grid points 0, 0.25, ... 10.0 s: the 10 s boundary lands inside the last
    // block (float rounding), so 41 events including both endpoints
    CHECK(nEvents == 41, "sync: 41 grid events in 10 s at 120 bpm 1/8 (incl. endpoints)");
    CHECK(aligned, "sync: all events on grid boundaries");
  }

  // 6. cooldown enforced
  {
    SchedulerSettings cs;
    cs.mode = ETriggerMode::Free;
    cs.intervalMin = cs.intervalMax = 0.01;
    cs.cooldown = 0.08;
    RunResult cr = Simulate(99, 5.0, cs);
    bool ok = true;
    for (size_t i = 1; i < cr.events.size(); i++)
      if (cr.events[i].time - cr.events[i - 1].time < 0.08 * 48000.0 - 1.0) ok = false;
    CHECK(ok, "cooldown: no events closer than 80 ms");
  }

  // 7. voice pool renders finite audio and respects max voices
  {
    PRNG rng; rng.Seed(1);
    VoicePool pool;
    for (int i = 0; i < 32; i++)
    {
      VoiceSpec spec; spec.duration = 1.0; spec.gain = 0.5f;
      pool.Trigger(spec, 48000.0, 4, static_cast<uint64_t>(i + 1));
    }
    CHECK(pool.ActiveCount() <= 4, "voice pool: active count capped at 4");
    float L[512] = {0}, R[512] = {0};
    pool.Render(L, R, 512);
    bool finite = true;
    for (int i = 0; i < 512; i++) if (!std::isfinite(L[i]) || !std::isfinite(R[i])) finite = false;
    CHECK(finite, "voice pool: output finite");
  }

  // 8. scale quantization (v1.1 TONE)
  {
    int notes[128];
    const int mask = ScalePresetMask(kScaleMinor);
    const int n = BuildNoteList(mask, 0, 2, 5, notes, 128);
    CHECK(n == 28, "scale: C minor oct 2-5 yields 28 notes");
    CHECK(notes[0] == 36, "scale: first note is C2 (MIDI 36)");
    bool inMask = true;
    for (int i = 0; i < n; i++) if (!(mask & (1 << (notes[i] % 12)))) inMask = false;
    CHECK(inMask, "scale: every note inside the mask");
    const int n0 = BuildNoteList(0, 5, 3, 4, notes, 128);
    CHECK(n0 == 2 && notes[0] % 12 == 5, "scale: empty mask falls back to root");
    CHECK(ScalePresetMask(kScaleMajor) == 2741, "scale: major mask bits");
    CHECK(std::abs(NoteToFreq(69) - 440.0) < 1e-9, "scale: A4 = 440 Hz");
  }

  // 9. enable switches gate the scheduler (v1.1)
  {
    SchedulerSettings cs;
    cs.mode = ETriggerMode::Free;
    cs.intervalMin = cs.intervalMax = 0.01;
    cs.cooldown = 0.0;
    for (int i = 0; i < 4; i++) { cs.weights[i] = 25.0; cs.typeEnabled[i] = false; }
    RunResult off = Simulate(5, 2.0, cs);
    CHECK(off.events.empty(), "switches: all off yields no events");
    cs.typeEnabled[3] = true;
    RunResult toneOnly = Simulate(5, 2.0, cs);
    bool allTone = !toneOnly.events.empty();
    for (auto& e : toneOnly.events) if (e.type != EEventType::Tone) allTone = false;
    CHECK(allTone, "switches: tone-only yields only tone events");
  }

  // 10. tone voice: hard gate clicks vs soft fades (v1.1)
  {
    VoiceSpec spec;
    spec.type = EEventType::Tone;
    spec.toneWave = 3; // square
    spec.freq = 440.0;
    spec.duration = 0.05;
    spec.gain = 0.5f;
    spec.hardEdge = true;
    Voice hard; hard.Trigger(spec, 48000.0, 7);
    float L[64] = {0}, R[64] = {0};
    hard.Render(L, R, 64);
    CHECK(std::abs(L[0]) > 0.3f, "tone: hard edge starts at full level");
    spec.hardEdge = false;
    Voice soft; soft.Trigger(spec, 48000.0, 7);
    memset(L, 0, sizeof(L)); memset(R, 0, sizeof(R));
    soft.Render(L, R, 64);
    CHECK(std::abs(L[0]) < 1e-6f, "tone: soft edge fades in from zero");
    bool finite = true;
    for (int i = 0; i < 64; i++) if (!std::isfinite(L[i])) finite = false;
    CHECK(finite, "tone: output finite");
  }

  // 11. sample region bounds forward and reverse (v1.1 pool prep)
  {
    SampleData d;
    d.nChannels = 1; d.sampleRate = 48000.0; d.nFrames = 1000;
    d.ch[0].resize(1000);
    for (int i = 0; i < 1000; i++)
      d.ch[0][i] = (i >= 200 && i < 600) ? 0.5f : 0.0f;
    VoiceSpec spec;
    spec.type = EEventType::Sample;
    spec.sample = &d;
    spec.rate = 1.0;
    spec.startFrac = 0.2; spec.endFrac = 0.6;
    spec.gain = 1.f;
    Voice fwd; fwd.Trigger(spec, 48000.0, 3);
    int frames = 0;
    float L[128], R[128];
    while (fwd.active && frames < 4000) { fwd.Render(L, R, 128); frames += 128; }
    CHECK(frames >= 400 && frames <= 528, "region: forward plays ~400 frames (0.2-0.6)");
    spec.reverse = true;
    Voice rev; rev.Trigger(spec, 48000.0, 3);
    frames = 0;
    while (rev.active && frames < 4000) { rev.Render(L, R, 128); frames += 128; }
    CHECK(frames >= 400 && frames <= 528, "region: reverse plays the same span");

    // The selected region contains audio while the tail of the sample is
    // silent. Reverse playback must therefore produce audible output instead
    // of starting from the unselected tail.
    memset(L, 0, sizeof(L)); memset(R, 0, sizeof(R));
    rev.Trigger(spec, 48000.0, 3);
    rev.Render(L, R, 128);
    bool heard = false;
    for (int i = 24; i < 100; i++)
      if (std::abs(L[i]) > 1e-4f) { heard = true; break; }
    CHECK(heard, "region: reverse starts inside selected region");
  }

  printf(gFailures == 0 ? "\nALL DSP TESTS PASS\n" : "\n%d TEST(S) FAILED\n", gFailures);
  return gFailures == 0 ? 0 : 1;
}
