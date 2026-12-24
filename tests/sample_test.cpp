// M2 acceptance tests: sample decoding, playback (pitch/reverse/random start),
// and block-size-independent determinism with sample events.
#include <cstdio>
#include <cmath>
#include <cstring>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <vector>
#include <string>

#include "dsp/PRNG.h"
#include "dsp/Scheduler.h"
#include "dsp/Voices.h"
#include "dsp/Sample.h"
#include "dsp/SampleDecoder.h"

using namespace sosorry;

static int gFailures = 0;
#define CHECK(cond, msg) do { \
  if (cond) printf("PASS: %s\n", msg); \
  else { printf("FAIL: %s\n", msg); gFailures++; } \
} while (0)

// ---- helpers ----

static SampleData MakeSine(int frames, double sr, int channels)
{
  SampleData s;
  s.nChannels = channels;
  s.sampleRate = sr;
  s.nFrames = frames;
  for (int c = 0; c < channels; c++)
  {
    s.ch[c].resize(frames);
    for (int i = 0; i < frames; i++)
      s.ch[c][i] = 0.5f * std::sin(2.0 * 3.14159265358979 * 440.0 * i / sr + c * 0.7);
  }
  return s;
}

static void PutBE32(std::vector<uint8_t>& v, uint32_t x)
{
  v.push_back(x >> 24); v.push_back(x >> 16); v.push_back(x >> 8); v.push_back(x);
}
static void PutBE16(std::vector<uint8_t>& v, uint16_t x)
{
  v.push_back(x >> 8); v.push_back(x);
}

// 80-bit IEEE extended for AIFF sample rate
static void PutExtended(std::vector<uint8_t>& v, double rate)
{
  int exp = 0;
  double f = std::frexp(rate, &exp); // rate = f * 2^exp, 0.5<=f<1
  uint64_t mant = static_cast<uint64_t>(f * 18446744073709551616.0); // f * 2^64
  const int biased = exp + 16383 - 1;
  v.push_back(static_cast<uint8_t>(biased >> 8));
  v.push_back(static_cast<uint8_t>(biased));
  for (int i = 7; i >= 0; i--) v.push_back(static_cast<uint8_t>(mant >> (i * 8)));
}

static std::vector<uint8_t> MakeAiff16(const std::vector<int16_t>& interleaved, int channels, int frames, double sr)
{
  std::vector<uint8_t> body;
  // COMM
  body.insert(body.end(), {'C','O','M','M'}); PutBE32(body, 18);
  PutBE16(body, channels); PutBE32(body, frames); PutBE16(body, 16);
  PutExtended(body, sr);
  // SSND
  body.insert(body.end(), {'S','S','N','D'}); PutBE32(body, 8 + frames * channels * 2);
  PutBE32(body, 0); PutBE32(body, 0);
  for (int16_t x : interleaved) PutBE16(body, static_cast<uint16_t>(x));
  std::vector<uint8_t> out;
  out.insert(out.end(), {'F','O','R','M'}); PutBE32(out, 4 + body.size());
  out.insert(out.end(), {'A','I','F','F'});
  out.insert(out.end(), body.begin(), body.end());
  return out;
}

static bool WriteFile(const std::filesystem::path& path, const std::vector<uint8_t>& data)
{
  std::ofstream file(path, std::ios::binary);
  file.write(reinterpret_cast<const char*>(data.data()), data.size());
  file.close();
  return file.good();
}

static std::vector<uint8_t> MakeWav24(int frames, int32_t value)
{
  std::vector<uint8_t> bytes;
  const auto fourCC = [&](const char* id) { bytes.insert(bytes.end(), id, id + 4); };
  const auto le = [&](uint32_t n, int width) {
    for (int i = 0; i < width; ++i)
      bytes.push_back(static_cast<uint8_t>(n >> (8 * i)));
  };

  fourCC("RIFF"); le(48 + frames * 6, 4); fourCC("WAVE");
  fourCC("fmt "); le(16, 4);
  le(1, 2); le(2, 2); le(48000, 4); le(48000 * 6, 4); le(6, 2); le(24, 2);
  fourCC("JUNK"); le(4, 4); le(0, 4);
  fourCC("data"); le(frames * 6, 4);
  for (int i = 0; i < frames; ++i)
  {
    le(value, 3);
    le(-value, 3);
  }
  return bytes;
}

// ---- full-pipeline determinism with sample events ----

static std::vector<float> SimWithSamples(uint64_t seed, int blockSize)
{
  const double sr = 48000.0;
  PRNG schedRNG, voiceRNG;
  schedRNG.Seed(seed);
  voiceRNG.Seed(seed ^ 0x5053524E44564F53ULL);
  Scheduler sched; sched.Reset();
  VoicePool pool;
  SchedulerSettings s;
  s.mode = ETriggerMode::Free;
  s.intervalMin = 0.05; s.intervalMax = 0.3; s.cooldown = 0.0;
  s.weights[0] = 20; s.weights[1] = 20; s.weights[2] = 60;
  TransportInfo t;
  const SampleData* builtin = GetBuiltinSample();
  std::vector<float> out;
  const int total = 480000;
  for (int start = 0; start < total; start += blockSize)
  {
    const int n = std::min(blockSize, total - start);
    TriggerEvent evs[Scheduler::kMaxEventsPerBlock];
    int nEv = 0;
    sched.Generate(start, n, sr, s, t, schedRNG, evs, Scheduler::kMaxEventsPerBlock, nEv);
    std::vector<float> L(n, 0), R(n, 0);
    int prev = 0;
    for (int e = 0; e < nEv; e++)
    {
      const int off = std::min(std::max(evs[e].offset, 0), n);
      if (off > prev) pool.Render(L.data() + prev, R.data() + prev, off - prev);
      VoiceSpec spec;
      spec.type = evs[e].type;
      spec.pan = static_cast<float>(voiceRNG.Range(-1, 1));
      if (spec.type == EEventType::Sample)
      {
        spec.sample = builtin;
        spec.rate = builtin->sampleRate / sr * std::pow(2.0, voiceRNG.Range(-5, 5) / 12.0);
        spec.reverse = voiceRNG.Uniform() < 0.2;
        spec.startFrac = voiceRNG.Range(0.0, 0.6);
        spec.gain = static_cast<float>(voiceRNG.Range(0.25, 1.0));
      }
      else
      {
        spec.duration = voiceRNG.Range(0.03, 0.4);
        spec.gain = static_cast<float>(voiceRNG.Range(0.05, 0.5));
        spec.cutoff = static_cast<float>(voiceRNG.Range(200, 8000));
        spec.noiseType = voiceRNG.Int(3);
        spec.shape = voiceRNG.Int(3);
      }
      pool.Trigger(spec, sr, 4, voiceRNG.Next());
      prev = off;
    }
    if (prev < n) pool.Render(L.data() + prev, R.data() + prev, n - prev);
    for (int i = 0; i < n; i++) { out.push_back(L[i]); out.push_back(R[i]); }
  }
  return out;
}

int main()
{
  // 1. builtin resource
  const SampleData* b = GetBuiltinSample();
  CHECK(b->Valid() && b->nFrames == 75840 && b->nChannels == 2 && b->sampleRate == 48000.0,
        "builtin: trimmed tag 75840 frames stereo 48k");
  float peak = 0;
  for (int i = 0; i < b->nFrames; i++) peak = std::max(peak, std::abs(b->ch[0][i]));
  CHECK(peak > 0.1f && peak <= 1.0f, "builtin: sane peak level");

  {
    const auto path = std::filesystem::u8path(u8"sosorry-\u91c7\u6837-test.wav");
    const int frames = 128;
    CHECK(WriteFile(path, MakeWav24(frames, 0x280000)), "fixture: wrote stereo 24-bit wav");
    SampleData* w = DecodeAudioFile(path.u8string().c_str());
    CHECK(w && w->Valid() && w->sampleRate == 48000.0 && w->nChannels == 2 && w->nFrames == frames,
          "decoder: 24-bit wav with extra chunk and Unicode path");
    CHECK(w && w->ch[0][0] == 0.3125f && w->ch[1][0] == -0.3125f, "decoder: wav PCM matches expected amplitude");
    delete w;
    std::filesystem::remove(path);
  }

  // 3. AIFF roundtrip (16-bit stereo, non-48k rate)
  {
    const int frames = 1000, ch = 2;
    std::vector<int16_t> pcm(frames * ch);
    for (int i = 0; i < frames * ch; i++) pcm[i] = static_cast<int16_t>((i * 37) % 32768 - 16384);
    auto aiff = MakeAiff16(pcm, ch, frames, 44100.0);
    // Keep the fixture path relative so the test runs on Windows as well as
    // Unix-like systems. The file is removed immediately after decoding.
    const auto path = std::filesystem::u8path(u8"sosorry-\u91c7\u6837-test.aiff");
    CHECK(WriteFile(path, aiff), "fixture: wrote stereo AIFF");
    SampleData* a = DecodeAudioFile(path.u8string().c_str());
    bool ok = a && a->nFrames == frames && a->nChannels == 2 && std::abs(a->sampleRate - 44100.0) < 0.01;
    if (ok)
      for (int i = 0; i < frames * ch && ok; i++)
      {
        const float expect = pcm[i] / 32768.0f;
        const float got = a->ch[i % ch][i / ch];
        if (std::abs(got - expect) > 1e-6f) ok = false;
      }
    CHECK(ok, "decoder: AIFF 16-bit stereo roundtrip exact");
    delete a;
    std::filesystem::remove(path);
  }

  // 4. forward playback matches source (mid region, unity rate, pan center)
  {
    SampleData s = MakeSine(4800, 48000.0, 2);
    VoicePool pool;
    VoiceSpec spec;
    spec.type = EEventType::Sample;
    spec.sample = &s;
    spec.rate = 1.0;
    spec.gain = 1.0f;
    spec.pan = 0.0f;
    pool.Trigger(spec, 48000.0, 4, 123);
    std::vector<float> L(4800, 0), R(4800, 0);
    pool.Render(L.data(), R.data(), 4800);
    const float center = std::cos(3.14159265358979 / 4.0);
    bool ok = true;
    for (int i = 200; i < 4500 && ok; i++)
      if (std::abs(L[i] - s.ch[0][i] * center) > 1e-4f) ok = false;
    CHECK(ok, "sample voice: forward unity-rate playback matches source");
    CHECK(!pool.IsSampleInUse(&s), "sample voice: finished voice releases sample ref");
  }

  // 5. reverse playback
  {
    SampleData s = MakeSine(4800, 48000.0, 1);
    VoicePool pool;
    VoiceSpec spec;
    spec.type = EEventType::Sample;
    spec.sample = &s;
    spec.rate = 1.0;
    spec.reverse = true;
    spec.gain = 1.0f;
    pool.Trigger(spec, 48000.0, 4, 123);
    std::vector<float> L(4800, 0), R(4800, 0);
    pool.Render(L.data(), R.data(), 4800);
    const float center = std::cos(3.14159265358979 / 4.0);
    bool ok = true;
    for (int i = 200; i < 4500 && ok; i++)
      if (std::abs(L[i] - s.ch[0][4799 - i] * center) > 1e-4f) ok = false;
    CHECK(ok, "sample voice: reverse playback mirrors source");
  }

  // 6. octave-up pitch halves duration; random start shortens it
  {
    SampleData s = MakeSine(9600, 48000.0, 1);
    VoicePool pool;
    VoiceSpec spec;
    spec.type = EEventType::Sample;
    spec.sample = &s;
    spec.rate = 2.0;
    spec.gain = 1.0f;
    pool.Trigger(spec, 48000.0, 4, 123);
    std::vector<float> L(9600, 0), R(9600, 0);
    pool.Render(L.data(), R.data(), 9600);
    CHECK(pool.ActiveCount() == 0, "sample voice: 2x rate finishes in half the frames");
    spec.startFrac = 0.5;
    spec.rate = 1.0;
    pool.Trigger(spec, 48000.0, 4, 123);
    memset(L.data(), 0, L.size() * sizeof(float));
    pool.Render(L.data(), R.data(), 4800);
    CHECK(pool.ActiveCount() == 0, "sample voice: 50% random start plays remaining half");
  }

  // 7. host resampling: 44.1k sample at 96k host runs ~2.177x source frames/sample
  {
    SampleData s = MakeSine(4410, 44100.0, 1); // 0.1 s
    VoicePool pool;
    VoiceSpec spec;
    spec.type = EEventType::Sample;
    spec.sample = &s;
    spec.rate = 44100.0 / 96000.0;
    spec.gain = 1.0f;
    pool.Trigger(spec, 96000.0, 4, 123);
    std::vector<float> L(9600, 0), R(9600, 0);
    pool.Render(L.data(), R.data(), 9600);
    CHECK(pool.ActiveCount() == 0, "sample voice: resampled to host rate, ~0.1 s at 96k");
  }

  // 8. determinism with sample events across block sizes
  {
    auto a = SimWithSamples(777, 512);
    auto c = SimWithSamples(777, 128);
    CHECK(a.size() == c.size() && memcmp(a.data(), c.data(), a.size() * sizeof(float)) == 0,
          "determinism: sample+noise mix bit-identical at 128 vs 512");
    auto d = SimWithSamples(778, 512);
    CHECK(memcmp(a.data(), d.data(), a.size() * sizeof(float)) != 0,
          "determinism: different seed gives different audio");
    float mx = 0;
    for (float v : a) mx = std::max(mx, std::abs(v));
    CHECK(std::isfinite(mx) && mx > 0.01f, "sample events actually produce audio");
  }

  // 9. Built-in resources use the same WAV decoder without a filesystem path.
  {
    const auto wav = MakeWav24(64, 0x280000);
    auto sample = std::unique_ptr<SampleData>(DecodeWaveMemory(wav.data(), wav.size()));
    CHECK(sample && sample->nFrames == 64 && sample->nChannels == 2 &&
          sample->sampleRate == 48000.0 && sample->ch[0][0] > 0.0f && sample->ch[1][0] < 0.0f,
          "embedded WAV decodes from memory");
    CHECK(!DecodeWaveMemory(wav.data(), 16) && !DecodeWaveMemory(nullptr, 0),
          "embedded WAV rejects truncated or missing bytes");
  }

  printf(gFailures ? "\n%d FAILURES\n" : "\nALL SAMPLE TESTS PASSED\n", gFailures);
  return gFailures ? 1 : 0;
}
