#pragma once

// Seeded PRNG: xoshiro256** with splitmix64 seeding.
// All randomness in SoSorry flows through one instance so that a given seed
// reproduces the exact same event sequence (offline renders == realtime).

#include <cstdint>
#include <cmath>

namespace sosorry
{
class PRNG
{
public:
  void Seed(uint64_t seed)
  {
    // splitmix64 to expand the seed into the 256-bit state
    uint64_t z = seed + 0x9E3779B97F4A7C15ULL;
    for (int i = 0; i < 4; i++)
    {
      z += 0x9E3779B97F4A7C15ULL;
      uint64_t x = z;
      x = (x ^ (x >> 30)) * 0xBF58476D1CE4E5B9ULL;
      x = (x ^ (x >> 27)) * 0x94D049BB133111EBULL;
      mState[i] = x ^ (x >> 31);
    }
  }

  uint64_t Next()
  {
    const uint64_t result = Rotl(mState[1] * 5, 7) * 9;
    const uint64_t t = mState[1] << 17;
    mState[2] ^= mState[0];
    mState[3] ^= mState[1];
    mState[1] ^= mState[2];
    mState[0] ^= mState[3];
    mState[2] ^= t;
    mState[3] = Rotl(mState[3], 45);
    return result;
  }

  // uniform double in [0, 1)
  double Uniform() { return static_cast<double>(Next() >> 11) * 0x1.0p-53; }

  double Range(double lo, double hi) { return lo + (hi - lo) * Uniform(); }

  int Int(int n) { return static_cast<int>(Uniform() * n); }

  // exponential distribution, mean = 1/rate (Poisson process inter-arrival)
  double Exponential(double rate)
  {
    double u = Uniform();
    if (u <= 0.0) u = 1e-12;
    return -std::log(u) / rate;
  }

private:
  static uint64_t Rotl(uint64_t x, int k) { return (x << k) | (x >> (64 - k)); }
  uint64_t mState[4] = {1, 2, 3, 4};
};
} // namespace sosorry