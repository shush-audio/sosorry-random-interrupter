#include "SampleDecoder.h"

#define DR_WAV_IMPLEMENTATION
#include "third_party/dr_wav.h"

#include <cstdio>
#include <cstring>
#include <cmath>
#include <filesystem>
#include <vector>

namespace sosorry
{
static FILE* OpenSampleFile(const std::filesystem::path& path)
{
#ifdef _WIN32
  return _wfopen(path.c_str(), L"rb");
#else
  return fopen(path.c_str(), "rb");
#endif
}

static SampleData* DecodeOpenWave(drwav& w)
{
  const drwav_uint64 maxFrames = static_cast<drwav_uint64>(kMaxUserSampleSeconds * w.sampleRate);
  const drwav_uint64 nFrames = std::min(w.totalPCMFrameCount, maxFrames);
  std::vector<float> interleaved(static_cast<size_t>(nFrames) * w.channels);
  const drwav_uint64 got = drwav_read_pcm_frames_f32(&w, nFrames, interleaved.data());
  const int ch = w.channels;
  const double sr = w.sampleRate;
  drwav_uninit(&w);
  if (got < 8 || ch < 1) return nullptr;

  SampleData* s = new SampleData();
  s->nChannels = std::min(ch, 2); // downmix anything beyond stereo by dropping
  s->sampleRate = sr;
  s->nFrames = static_cast<int>(got);
  for (int c = 0; c < s->nChannels; c++)
  {
    s->ch[c].resize(s->nFrames);
    for (int i = 0; i < s->nFrames; i++)
      s->ch[c][i] = interleaved[static_cast<size_t>(i) * ch + c];
  }
  return s;
}

static SampleData* DecodeWav(const std::filesystem::path& path)
{
  drwav w;
#ifdef _WIN32
  const bool opened = drwav_init_file_w(&w, path.c_str(), nullptr);
#else
  const bool opened = drwav_init_file(&w, path.c_str(), nullptr);
#endif
  return opened ? DecodeOpenWave(w) : nullptr;
}

SampleData* DecodeWaveMemory(const void* bytes, std::size_t length)
{
  drwav w;
  return bytes && length && drwav_init_memory(&w, bytes, length, nullptr)
    ? DecodeOpenWave(w) : nullptr;
}

// ---- minimal AIFF/AIFC reader (uncompressed PCM only) ----

static uint32_t BE32(const uint8_t* p) { return (uint32_t(p[0]) << 24) | (uint32_t(p[1]) << 16) | (uint32_t(p[2]) << 8) | p[3]; }
static uint16_t BE16(const uint8_t* p) { return (uint16_t(p[0]) << 8) | p[1]; }

static double ExtendedToDouble(const uint8_t* b) // 80-bit IEEE extended
{
  const int sign = b[0] & 0x80;
  const int exp = ((b[0] & 0x7F) << 8) | b[1];
  uint64_t mant = 0;
  for (int i = 2; i < 10; i++) mant = (mant << 8) | b[i];
  if (exp == 0 && mant == 0) return 0.0;
  const double f = std::ldexp(static_cast<double>(mant), exp - 16383 - 63);
  return sign ? -f : f;
}

static SampleData* DecodeAiff(const std::vector<uint8_t>& b)
{
  if (b.size() < 12 || memcmp(b.data(), "FORM", 4) != 0) return nullptr;
  const bool aifc = memcmp(b.data() + 8, "AIFC", 4) == 0;
  if (!aifc && memcmp(b.data() + 8, "AIFF", 4) != 0) return nullptr;

  int channels = 0, bits = 0;
  uint32_t nFrames = 0;
  double sr = 0.0;
  bool littleEndian = false;
  const uint8_t* ssnd = nullptr;
  uint32_t ssndSize = 0, ssndOffset = 0;

  size_t pos = 12;
  while (pos + 8 <= b.size())
  {
    const uint8_t* id = b.data() + pos;
    const uint32_t sz = BE32(b.data() + pos + 4);
    const size_t body = pos + 8;
    if (body + sz > b.size()) break;
    if (!memcmp(id, "COMM", 4) && sz >= 18)
    {
      channels = BE16(b.data() + body);
      nFrames = BE32(b.data() + body + 2);
      bits = BE16(b.data() + body + 6);
      sr = ExtendedToDouble(b.data() + body + 8);
      if (aifc && sz >= 22)
      {
        const uint8_t* comp = b.data() + body + 18;
        if (!memcmp(comp, "NONE", 4)) littleEndian = false;
        else if (!memcmp(comp, "sowt", 4)) littleEndian = true;
        else return nullptr; // compressed AIFC not supported
      }
    }
    else if (!memcmp(id, "SSND", 4) && sz >= 8)
    {
      ssndOffset = BE32(b.data() + body);
      ssnd = b.data() + body + 8;
      ssndSize = sz - 8;
    }
    pos = body + sz + (sz & 1);
  }

  if (!ssnd || channels < 1 || sr <= 0.0 || nFrames < 8) return nullptr;
  if (bits != 8 && bits != 16 && bits != 24 && bits != 32) return nullptr;
  const int bytesPer = bits / 8;
  const uint32_t maxFrames = static_cast<uint32_t>(kMaxUserSampleSeconds * sr);
  nFrames = std::min(nFrames, maxFrames);
  if (ssndOffset + uint64_t(nFrames) * channels * bytesPer > ssndSize) return nullptr;

  SampleData* s = new SampleData();
  s->nChannels = std::min(channels, 2);
  s->sampleRate = sr;
  s->nFrames = static_cast<int>(nFrames);
  const double scale = 1.0 / std::ldexp(1.0, bits - 1);
  const uint8_t* p = ssnd + ssndOffset;
  for (int c = 0; c < s->nChannels; c++)
  {
    s->ch[c].resize(s->nFrames);
    for (uint32_t i = 0; i < nFrames; i++)
    {
      const uint8_t* f = p + (size_t(i) * channels + c) * bytesPer;
      int32_t v = 0;
      if (bits == 8)
      {
        v = int8_t(f[0]); // AIFF 8-bit is signed
      }
      else if (littleEndian)
      {
        for (int k = bytesPer - 1; k >= 0; k--) v = (v << 8) | f[k];
      }
      else
      {
        for (int k = 0; k < bytesPer; k++) v = (v << 8) | f[k];
      }
      if (bits == 16) v = int16_t(v);
      else if (bits == 24 && (v & 0x800000)) v -= 0x1000000;
      s->ch[c][i] = static_cast<float>(v * scale);
    }
  }
  return s;
}

SampleData* DecodeAudioFile(const char* path)
{
  if (!path || !path[0]) return nullptr;
  const auto filePath = std::filesystem::u8path(path);
  FILE* fp = OpenSampleFile(filePath);
  if (!fp) return nullptr;
  uint8_t header[12] = {0};
  const size_t got = fread(header, 1, 12, fp);
  fclose(fp);
  if (got < 12) return nullptr;

  if (!memcmp(header, "RIFF", 4) && !memcmp(header + 8, "WAVE", 4))
    return DecodeWav(filePath);
  if (!memcmp(header, "FORM", 4) && (!memcmp(header + 8, "AIFF", 4) || !memcmp(header + 8, "AIFC", 4)))
  {
    fp = OpenSampleFile(filePath);
    if (!fp) return nullptr;
    std::vector<uint8_t> b;
    uint8_t buf[65536];
    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), fp)) > 0)
    {
      b.insert(b.end(), buf, buf + n);
      if (b.size() > 256u * 1024u * 1024u) break; // 256 MB sanity cap
    }
    fclose(fp);
    return DecodeAiff(b);
  }
  return nullptr;
}
} // namespace sosorry
