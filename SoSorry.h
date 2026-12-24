#pragma once

#include <array>
#include <vector>
#include <memory>
#include <string>

#include "IPlug_include_in_plug_hdr.h"
#include "IPlugQueue.h"
#include "dsp/PRNG.h"
#include "dsp/Scheduler.h"
#include "dsp/Voices.h"
#include "dsp/Sample.h"
#include "dsp/SampleDecoder.h"

#if IPLUG_EDITOR
#include "ui/SoSorryUI.h"
#endif

const int kNumPresets = 12;

enum EParams
{
  // trigger
  kMode = 0,        // Free / Sync / Poisson
  kIntervalMin,     // ms
  kIntervalMax,     // ms
  kGrid,            // note value
  kProb,            // %
  kDensity,         // events / s
  kCluster,         // %
  kCooldown,        // ms
  kMaxVoices,
  kSeed,
  kSeedLock,
  // event weights
  kWeightNoise,
  kWeightCrackle,
  kWeightSample,
  // noise voice
  kNoiseType,       // white / pink / brown / random
  kNoiseCutMin,     // Hz
  kNoiseCutMax,     // Hz
  kNoiseDurMin,     // ms
  kNoiseDurMax,     // ms
  kNoiseGainMin,    // dB
  kNoiseGainMax,    // dB
  // crackle voice
  kCrackleShape,    // exp / lin / tri / random
  kCrackleDurMin,   // ms
  kCrackleDurMax,   // ms
  kCrackleGainMin,  // dB
  kCrackleGainMax,  // dB
  kPanSpread,       // %
  // sample voice (M2)
  kPitchRange,      // semitones
  kReverseProb,     // %
  kRandomStart,     // bool
  kSampleGainMin,   // dB
  kSampleGainMax,   // dB
  // output
  kMix,             // % event level (dry always passes)
  kGain,            // dB
  kLimiterOn,       // tanh soft clip
  kDrive,
  // ui
  kChatMute,
  // v1.1: per-source enable switches
  kNoiseOn, kCrackleOn, kSampleOn, kToneOn,
  // v1.1: TONE source (unified tone + glitch pulse)
  kWeightTone,
  kToneWave,      // sine / tri / saw / square / pulse / random
  kTonePulse,     // glitch pulse style (short, high, hard, wide pan)
  kToneEdge,      // false = soft fades, true = hard gate
  kToneFollow,    // pulse style follows the scale instead of the high band
  kToneRoot,      // 0..11 (C..B)
  kToneOctLo, kToneOctHi,
  kScalePreset,   // 8 presets + custom
  kScaleMask,     // 12-bit semitone mask relative to root
  kToneLenMin, kToneLenMax,   // ms (pulse clamps to 1..15)
  kToneGainMin, kToneGainMax, // dB
  // v1.1: ui state
  kViewMode,      // Legacy view parameter, retained for host/state compatibility
  kLang,          // 0 = EN, 1 = ZH
  kNumParams
};

enum EGridValues
{
  kGrid1_4 = 0, kGrid1_8, kGrid1_16, kGrid1_32, kGrid1_8T, kGrid1_16T, kNumGrids
};

using namespace iplug;
using namespace igraphics;

class SoSorry final : public Plugin
{
public:
  SoSorry(const InstanceInfo& info);

  // state: params + embedded sample pool
  bool SerializeState(IByteChunk& chunk) const override;
  int UnserializeState(const IByteChunk& chunk, int startPos) override;
  void OnIdle() override;

  // Main thread: decode a wav/aiff and append it to the pool (lock-free handoff).
  bool AddSampleFile(const char* path);
  void RemovePoolEntry(int idx);
  void SetPoolRegion(int idx, double a, double b);
  void SelectPoolEntry(int idx);
  int PoolSize() const { return static_cast<int>(mUIPool.size()); }
  int PoolSelected() const { return mSelected; }
  const sosorry::SampleData* PoolSample(int idx) const;
  const char* PoolName(int idx) const;
  double PoolRegionA(int idx) const;
  double PoolRegionB(int idx) const;

  // UI thread: request an audition playback of the selected entry's region.
  void RequestAudition() { mAuditionReq.Push(mSelected); }

#if IPLUG_DSP
  void OnReset() override;
  void ProcessBlock(sample** inputs, sample** outputs, int nFrames) override;
#endif

private:
#if IPLUG_DSP
  void TriggerVoice(const sosorry::TriggerEvent& ev, double sr);

  sosorry::PRNG mRNG;      // scheduling stream: event times & types
  sosorry::PRNG mVoiceRNG; // voice stream: per-event params & noise samples
  sosorry::Scheduler mScheduler;
  sosorry::VoicePool mPool;
  sosorry::SchedulerSettings mSettings;
  uint64_t mSampleCounter = 0;
  int mActiveSeed = -1;
  WDL_TypedBuf<float> mWetL, mWetR;

  // audio-side pool ownership (see dsp/Sample.h protocol)
  const sosorry::SamplePool* mAudioPool = nullptr;
  static constexpr int kRetiredPoolCapacity = 32;
  const sosorry::SamplePool* mRetiredPools[kRetiredPoolCapacity] = {};
  int mRetiredCount = 0;
#endif

  bool AppendPoolEntry(std::shared_ptr<sosorry::SampleData> sample, const char* name);
  void PushPoolToAudio(); // main thread: snapshot mUIPool and hand it over
  void FlushPoolToAudio();

  // main-thread pool model
  struct UIEntry
  {
    std::shared_ptr<sosorry::SampleData> data;
    double a = 0.0, b = 1.0;
    std::string name;
  };
  std::vector<UIEntry> mUIPool;
  int mSelected = 0;
  std::unique_ptr<sosorry::SamplePool> mPendingPool;
  IPlugQueue<const sosorry::SamplePool*> mSampleToAudio{8};
  IPlugQueue<const sosorry::SamplePool*> mSampleToUI{8};

  // audio -> UI: fired event types (0 noise, 1 crackle, 2 sample)
  IPlugQueue<int> mEventsToUI{256};
  // UI -> audio: audition requests
  IPlugQueue<int> mAuditionReq{4};

#if IPLUG_EDITOR
  void OnUIClose() override;
  bool OnHostRequestingAboutBox() override;
  bool OnHostRequestingProductHelp() override;
  void UpdateEditorVisibility(IGraphics& graphics);
#ifdef OS_WIN
  void OnParentWindowResize(int width, int height) override;
  bool ConstrainEditorResize(int& width, int& height) const override;
#endif
  ssui::RobotControl* mRobotCtrl = nullptr;
  ssui::ChatControl* mChatCtrl = nullptr;
  ssui::TimelineControl* mTimelineCtrl = nullptr;
  ssui::WaveformControl* mWaveCtrl = nullptr;
  ssui::PoolBarControl* mPoolBarCtrl = nullptr;
  ssui::PresetControl* mPresetCtrl = nullptr;
  bool AddLibrarySample(int id);
  using RollSnapshot = std::array<double, kNumParams>;
  struct RollEdit { RollSnapshot before, after; };
  static constexpr size_t kRollHistoryLimit = 32;
  std::vector<RollEdit> mRollHistory;
  size_t mRollCursor = 0;
  RollSnapshot CaptureRollSnapshot() const;
  void ApplyRollSnapshot(const RollSnapshot& values);
  void RollDice();
  void UndoRoll();
  void RedoRoll();
  void UpdateRollButtons();
  ssui::DiceControl* mDiceCtrl = nullptr;
  IControl* mUndoCtrl = nullptr;
  IControl* mRedoCtrl = nullptr;
  std::vector<IControl*> mModeGroups[3];
  int mLastUIMode = -1;
  std::vector<IControl*> mToneGroups[2]; // 0 = scale rows, 1 = pulse rows
  int mLastTonePulse = -1;
  int mLastPoolSig = -1;
  int mLastLang = -1;
  bool mResizerAttached = false;
  int mIdleTick = 0;
#endif
};
