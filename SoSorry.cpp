#include "SoSorry.h"
#include "IPlug_include_in_plug_src.h"
#include "IControls.h"
#include "dsp/Scale.h"
#include <filesystem>
#include <initializer_list>
#include "IPlugPaths.h"
#include <random>

using namespace sosorry;
#if IPLUG_EDITOR
using namespace ssui;

ssui::ScopedLanguage::ScopedLanguage(const IEditorDelegate* delegate)
: mPrevious(Lang())
{
  if (delegate) SetLang(delegate->GetParam(kLang)->Int());
}
#endif

static const double kGridBeats[kNumGrids] = {1.0, 0.5, 0.25, 0.125, 1.0 / 3.0, 1.0 / 6.0};

static constexpr int kSampleChunkMagic = 0x53534D50; // 'SSMP' (v1 single sample)
static constexpr int kSampleChunkVersion = 1;
static constexpr int kPoolChunkMagic = 0x5353504C; // 'SSPL'
static constexpr int kPoolChunkVersion = 1;
static constexpr int kMaxPoolEntries = 16;
static constexpr double kMaxEntrySec = 10.0;
static constexpr double kMaxPoolSec = 60.0;
// Factory programs are sound-only. A separate chunk marker lets iPlug restore
// them through either the plugin editor or a host program change.
static constexpr bool IsSoundParameter(int index)
{
  return index != kViewMode && index != kLang && index != kChatMute;
}

static constexpr int kFactoryPresetMagic = 0x53534631; // SSF1
static constexpr int kStateMagic = 0x53535431; // 'SST1'
static constexpr int kStateVersion = 2;
static constexpr int kStateVersionV1 = 1;
static constexpr int kNumParamsV1 = 37;

#if IPLUG_EDITOR && defined OS_WIN
namespace {
std::filesystem::path EditorPreferencesPath()
{
  WDL_String path;
  iplug::INIPath(path, BUNDLE_NAME);
  return path.GetLength() ? std::filesystem::u8path(path.Get()) / "editor.ini" : std::filesystem::path{};
}

int ReadEditorPreference(const wchar_t* name, int fallback)
{
  const auto path = EditorPreferencesPath();
  return path.empty() ? fallback : GetPrivateProfileIntW(L"Editor", name, fallback, path.c_str());
}

void WriteEditorPreference(const wchar_t* name, int value)
{
  const auto path = EditorPreferencesPath();
  if (path.empty()) return;
  std::error_code error;
  std::filesystem::create_directories(path.parent_path(), error);
  if (!error)
    WritePrivateProfileStringW(L"Editor", name, std::to_wstring(value).c_str(), path.c_str());
}
}
#endif

SoSorry::SoSorry(const InstanceInfo& info)
: iplug::Plugin(info, MakeConfig(kNumParams, kNumPresets))
{
  // SoSorry is a generator: it keeps producing sound with silent input,
  // so it must never be put to sleep by the host (CLAP process status /
  // VST3 infinite tail).
  SetTailSize(kTailInfinite);

  GetParam(kMode)->InitEnum("Mode", 0, {"Free", "Sync", "Poisson"});
  GetParam(kIntervalMin)->InitDouble("Interval Min", 120., 10., 10000., 1., "ms");
  GetParam(kIntervalMax)->InitDouble("Interval Max", 2400., 20., 20000., 1., "ms");
  GetParam(kGrid)->InitEnum("Grid", kGrid1_8, {"1/4", "1/8", "1/16", "1/32", "1/8T", "1/16T"});
  GetParam(kProb)->InitDouble("Probability", 35., 0., 100., 0.1, "%");
  GetParam(kDensity)->InitDouble("Density", 1.5, 0.1, 20., 0.01, "/s");
  GetParam(kCluster)->InitDouble("Cluster", 40., 0., 100., 0.1, "%");
  GetParam(kCooldown)->InitDouble("Cooldown", 80., 0., 1000., 1., "ms");
  GetParam(kMaxVoices)->InitInt("Voices", 4, 1, 8);
  GetParam(kSeed)->InitInt("Seed", 48291, 0, 99999);
  GetParam(kSeedLock)->InitBool("Seed Lock", true);

  GetParam(kWeightNoise)->InitDouble("Noise Weight", 40., 0., 100., 0.1, "%");
  GetParam(kWeightCrackle)->InitDouble("Crackle Weight", 15., 0., 100., 0.1, "%");
  GetParam(kWeightSample)->InitDouble("Sample Weight", 45., 0., 100., 0.1, "%");

  GetParam(kNoiseType)->InitEnum("Noise Type", 3, {"White", "Pink", "Brown", "Random"});
  GetParam(kNoiseCutMin)->InitDouble("Noise Cutoff Min", 200., 20., 20000., 1., "Hz");
  GetParam(kNoiseCutMax)->InitDouble("Noise Cutoff Max", 8000., 20., 20000., 1., "Hz");
  GetParam(kNoiseDurMin)->InitDouble("Noise Length Min", 30., 1., 2000., 1., "ms");
  GetParam(kNoiseDurMax)->InitDouble("Noise Length Max", 400., 1., 2000., 1., "ms");
  GetParam(kNoiseGainMin)->InitDouble("Noise Gain Min", -24., -60., 0., 0.1, "dB");
  GetParam(kNoiseGainMax)->InitDouble("Noise Gain Max", -6., -60., 0., 0.1, "dB");

  GetParam(kCrackleShape)->InitEnum("Crackle Shape", 3, {"Exp", "Lin", "Tri", "Random"});
  GetParam(kCrackleDurMin)->InitDouble("Crackle Length Min", 1., 0.1, 100., 0.1, "ms");
  GetParam(kCrackleDurMax)->InitDouble("Crackle Length Max", 20., 0.1, 100., 0.1, "ms");
  GetParam(kCrackleGainMin)->InitDouble("Crackle Gain Min", -30., -60., 0., 0.1, "dB");
  GetParam(kCrackleGainMax)->InitDouble("Crackle Gain Max", -6., -60., 0., 0.1, "dB");
  GetParam(kPanSpread)->InitDouble("Pan Spread", 100., 0., 100., 0.1, "%");

  GetParam(kPitchRange)->InitDouble("Pitch Range", 5., 0., 12., 0.1, "st");
  GetParam(kReverseProb)->InitDouble("Reverse Prob", 20., 0., 100., 0.1, "%");
  GetParam(kRandomStart)->InitBool("Random Start", false);
  GetParam(kSampleGainMin)->InitDouble("Sample Gain Min", -12., -60., 0., 0.1, "dB");
  GetParam(kSampleGainMax)->InitDouble("Sample Gain Max", 0., -60., 0., 0.1, "dB");

  GetParam(kMix)->InitDouble("Mix", 100., 0., 100., 0.1, "%");
  GetParam(kGain)->InitDouble("Gain", 0., -60., 12., 0.1, "dB");
  GetParam(kLimiterOn)->InitBool("Limiter", true);
  GetParam(kDrive)->InitDouble("Drive", 2., 0.5, 10., 0.01);

  GetParam(kChatMute)->InitBool("Chat Mute", false);

  // v1.1: per-source enable switches
  GetParam(kNoiseOn)->InitBool("Noise On", true);
  GetParam(kCrackleOn)->InitBool("Crackle On", true);
  GetParam(kSampleOn)->InitBool("Sample On", true);
  GetParam(kToneOn)->InitBool("Tone On", true);

  // v1.1: TONE source. Weight defaults to 0 so Init and v1 projects sound identical.
  GetParam(kWeightTone)->InitDouble("Tone Weight", 0., 0., 100., 0.1, "%");
  GetParam(kToneWave)->InitEnum("Tone Wave", 0, {"Sine", "Tri", "Saw", "Square", "Pulse", "Random"});
  GetParam(kTonePulse)->InitBool("Tone Pulse", false);
  GetParam(kToneEdge)->InitBool("Tone Edge", false);
  GetParam(kToneFollow)->InitBool("Tone Follow Scale", false);
  GetParam(kToneRoot)->InitInt("Tone Root", 0, 0, 11);
  GetParam(kToneOctLo)->InitInt("Tone Octave Lo", 2, 0, 8);
  GetParam(kToneOctHi)->InitInt("Tone Octave Hi", 5, 0, 8);
  GetParam(kScalePreset)->InitEnum("Scale", kScaleMinor,
    {"Chromatic", "Major", "Minor", "Penta Maj", "Penta Min", "Blues", "Whole Tone", "Hirajoshi", "Custom"});
  GetParam(kScaleMask)->InitInt("Scale Mask", ScalePresetMask(kScaleMinor), 0, 4095);
  GetParam(kToneLenMin)->InitDouble("Tone Length Min", 20., 1., 500., 1., "ms");
  GetParam(kToneLenMax)->InitDouble("Tone Length Max", 180., 1., 500., 1., "ms");
  GetParam(kToneGainMin)->InitDouble("Tone Gain Min", -18., -60., 0., 0.1, "dB");
  GetParam(kToneGainMax)->InitDouble("Tone Gain Max", -6., -60., 0., 0.1, "dB");

  // v1.1: ui state
  GetParam(kViewMode)->InitEnum("View", 0, {"Sorry", "Advanced"});
  int preferredLanguage = 0;
#if IPLUG_EDITOR && defined OS_WIN
  preferredLanguage = std::clamp(ReadEditorPreference(L"Language", 0), 0, 1);
#endif
  GetParam(kLang)->InitEnum("Language", 0, {"EN", "ZH"});
  GetParam(kLang)->Set(preferredLanguage);

  // factory presets
  MakePresetFromNamedParams("Init", 0);
  MakePresetFromNamedParams("Ambient Drift", 12,
    kMode, 0, kIntervalMin, 800., kIntervalMax, 6000.,
    kWeightNoise, 70., kWeightCrackle, 20., kWeightSample, 10.,
    kNoiseType, 3, kNoiseDurMin, 400., kNoiseDurMax, 2000.,
    kNoiseGainMin, -30., kNoiseGainMax, -12., kCooldown, 200.);
  MakePresetFromNamedParams("Rhythmic Glitch", 10,
    kMode, 1, kGrid, (int)kGrid1_16, kProb, 45.,
    kWeightNoise, 20., kWeightCrackle, 55., kWeightSample, 25.,
    kCrackleDurMin, 1., kCrackleDurMax, 40., kCooldown, 30., kMaxVoices, 6);
  MakePresetFromNamedParams("Parrot Mode", 10,
    kMode, 0, kIntervalMin, 400., kIntervalMax, 1500.,
    kWeightNoise, 0., kWeightCrackle, 0., kWeightSample, 100.,
    kPitchRange, 7., kReverseProb, 35., kRandomStart, 1, kCooldown, 100.);
  MakePresetFromNamedParams("Poisson Static", 9,
    kMode, 2, kDensity, 6., kCluster, 70.,
    kWeightNoise, 65., kWeightCrackle, 30., kWeightSample, 5.,
    kNoiseType, 0, kNoiseDurMin, 10., kNoiseDurMax, 150.);
  MakePresetFromNamedParams("Glitch Test Card", 12,
    kMode, 1, kGrid, (int)kGrid1_16, kProb, 60.,
    kWeightNoise, 0., kWeightCrackle, 0., kWeightSample, 0., kWeightTone, 100.,
    kTonePulse, 1, kToneWave, 3, kToneLenMin, 1., kToneLenMax, 12.,
    kToneGainMin, -12., kToneGainMax, -3., kCooldown, 20., kMaxVoices, 6);
  MakePresetFromNamedParams("Broken Toy Keys", 12,
    kMode, 0, kIntervalMin, 300., kIntervalMax, 1200.,
    kWeightNoise, 10., kWeightCrackle, 15., kWeightSample, 0., kWeightTone, 75.,
    kToneWave, 3, kScalePreset, (int)kScalePentaMin, kToneRoot, 9,
    kToneOctLo, 3, kToneOctHi, 5, kToneLenMin, 60., kToneLenMax, 300.,
    kCooldown, 120.);

  const auto addPreset = [this](const char* name, std::initializer_list<std::pair<EParams, double>> overrides) {
    std::array<double, kNumParams> values{};
    for (int i = 0; i < kNumParams; ++i) values[i] = GetParam(i)->GetDefault();
    for (const auto& setting : overrides) values[setting.first] = setting.second;

    IByteChunk params;
    for (double value : values) params.Put(&value);
    MakePresetFromChunk(name, params);
  };

  addPreset("Dust Between Beats", {
    {kMode, 1}, {kGrid, kGrid1_16T}, {kProb, 48}, {kCooldown, 28}, {kMaxVoices, 3},
    {kNoiseOn, 0}, {kSampleOn, 0}, {kToneOn, 0}, {kWeightCrackle, 100},
    {kCrackleShape, 0}, {kCrackleDurMin, 0.8}, {kCrackleDurMax, 11},
    {kCrackleGainMin, -33}, {kCrackleGainMax, -13}, {kPanSpread, 85}, {kMix, 62}
  });
  addPreset("Underwater Radio", {
    {kMode, 0}, {kIntervalMin, 650}, {kIntervalMax, 2300}, {kCooldown, 180}, {kMaxVoices, 3},
    {kCrackleOn, 0}, {kSampleOn, 0}, {kToneOn, 0}, {kWeightNoise, 100},
    {kNoiseType, 2}, {kNoiseCutMin, 110}, {kNoiseCutMax, 960},
    {kNoiseDurMin, 240}, {kNoiseDurMax, 850}, {kNoiseGainMin, -29}, {kNoiseGainMax, -13},
    {kMix, 70}
  });
  addPreset("Reverse Cameo", {
    {kMode, 0}, {kIntervalMin, 550}, {kIntervalMax, 1750}, {kCooldown, 180}, {kMaxVoices, 3},
    {kNoiseOn, 0}, {kCrackleOn, 0}, {kToneOn, 0}, {kWeightSample, 100},
    {kPitchRange, 12}, {kReverseProb, 100}, {kRandomStart, 0},
    {kSampleGainMin, -19}, {kSampleGainMax, -8}, {kMix, 76}
  });
  addPreset("Pocket Signals", {
    {kMode, 2}, {kDensity, 8.5}, {kCluster, 62}, {kCooldown, 28}, {kMaxVoices, 4},
    {kNoiseOn, 0}, {kSampleOn, 0}, {kWeightTone, 77}, {kWeightCrackle, 23},
    {kToneWave, 1}, {kTonePulse, 1}, {kToneFollow, 1}, {kToneRoot, 9},
    {kScalePreset, kScaleHirajoshi}, {kToneOctLo, 5}, {kToneOctHi, 6},
    {kToneLenMin, 3}, {kToneLenMax, 13}, {kToneGainMin, -23}, {kToneGainMax, -11},
    {kCrackleDurMin, 1}, {kCrackleDurMax, 6}, {kCrackleGainMin, -33}, {kCrackleGainMax, -18},
    {kMix, 68}
  });
  addPreset("Many Small Apologies", {
    {kMode, 2}, {kDensity, 14}, {kCluster, 78}, {kCooldown, 24}, {kMaxVoices, 6},
    {kWeightNoise, 14}, {kWeightCrackle, 36}, {kWeightSample, 26}, {kWeightTone, 24},
    {kNoiseType, 1}, {kNoiseDurMin, 15}, {kNoiseDurMax, 95},
    {kNoiseGainMin, -32}, {kNoiseGainMax, -19}, {kCrackleDurMin, 0.6}, {kCrackleDurMax, 8},
    {kCrackleGainMin, -35}, {kCrackleGainMax, -17}, {kPitchRange, 9}, {kReverseProb, 42},
    {kRandomStart, 1}, {kSampleGainMin, -31}, {kSampleGainMax, -19},
    {kToneWave, 4}, {kToneEdge, 1}, {kScalePreset, kScaleWholeTone},
    {kToneOctLo, 4}, {kToneOctHi, 6}, {kToneLenMin, 12}, {kToneLenMax, 55},
    {kToneGainMin, -31}, {kToneGainMax, -18}, {kMix, 64}
  });

  for (int i = 0; i < NPresets(); ++i)
  {
    auto& params = GetPreset(i)->mChunk;
    IByteChunk factory;
    factory.Put(&kFactoryPresetMagic);
    factory.PutBytes(params.GetData(), params.Size());
    params.Clear();
    params.PutChunk(&factory);
  }

  GetBuiltinSample(); // force singleton init off the audio thread

  // default pool content: the built-in tag, deletable like any other entry
  {
    UIEntry e;
    e.data = std::shared_ptr<sosorry::SampleData>(const_cast<sosorry::SampleData*>(GetBuiltinSample()), [](sosorry::SampleData*) {});
    e.name = "builtin tag";
    mUIPool.push_back(e);
    PushPoolToAudio();
  }

#if IPLUG_EDITOR
  float initialScale = GetScaleForScreen(PLUG_WIDTH, PLUG_HEIGHT);
#ifdef OS_WIN
  const int preference = ReadEditorPreference(L"ZoomPermille", 0);
  if (preference >= 750 && preference <= 1750) initialScale = preference / 1000.f;
  // CLAP and VST3 hosts can query the editor size before opening its window.
  SetEditorSize(static_cast<int>(PLUG_WIDTH * initialScale), static_cast<int>(PLUG_HEIGHT * initialScale));
#endif
  mMakeGraphicsFunc = [this, initialScale]() {
    auto* graphics = MakeGraphics(*this, PLUG_WIDTH, PLUG_HEIGHT, PLUG_FPS, initialScale);
#ifdef OS_WIN
    graphics->SetScaleConstraints(kMinZoom, kMaxZoom);
    graphics->EnableTooltips(true);
    graphics->EnableMouseOver(true);
#endif
    return graphics;
  };

  mLayoutFunc = [&](IGraphics* pGraphics) {
    using namespace ssui;
#ifdef OS_WIN
    if (!mResizerAttached)
    {
      pGraphics->AttachCornerResizer(new ZoomCornerControl(pGraphics->GetBounds(),
        [](float scale) { WriteEditorPreference(L"ZoomPermille", static_cast<int>(std::lround(scale * 1000.f))); }));
      mResizerAttached = true;
    }
#endif
    pGraphics->LoadFont("Roboto-Regular", ROBOTO_FN);
    pGraphics->LoadFont("PatrickHand", "PatrickHand-Regular.ttf");
    pGraphics->LoadFont("SpaceMono", "SpaceMono-Regular.ttf");
    pGraphics->LoadFont("SoSorryZh", "SoSorryZh-Regular.ttf");
    mLastLang = GetParam(kLang)->Int();
    const ScopedLanguage language(this);
    mLastPoolSig = -1;
    const IRECT bounds = pGraphics->GetBounds();

    // paper desk + grain overlay (procedurally generated, license-free)
    pGraphics->AttachPanelBackground(kPaper);
    const IBitmap paper = pGraphics->LoadBitmap("paper.png");
    const IBitmap grain = pGraphics->LoadBitmap("grain.png");
    // Do not attach a bitmap control when an external resource is missing.
    // NanoVG dereferences the API bitmap during the first draw.
    if (paper.IsValid())
      pGraphics->AttachControl(new IBitmapControl(bounds, paper))->SetIgnoreMouse(true);
    if (grain.IsValid())
    {
      auto* texture = new IBitmapControl(bounds, grain);
      texture->SetBlend(IBlend(EBlend::Default, 0.22f));
      pGraphics->AttachControl(texture)->SetIgnoreMouse(true);
    }

    auto bpmFunc = [this]() { return GetTempo(); };
    pGraphics->AttachControl(new CollageDecorControl(bounds));

    // ---- shared vector styles (analog hardware on paper) ----
    const IVColorSpec knobColors{COLOR_TRANSPARENT, kKnobFace, kCoral, kInk, kHover, kShadow, kInkSoft, kCoral, kAmber};
    const IVStyle knobStyle(true, true, knobColors, IText(14, kInk, FontFor("PatrickHand")), IText(13, kInk, "Roboto-Regular", EAlign::Center, EVAlign::Bottom),
                            false, false, true, false, 1.f, 1.5f, 1.f, 0.72f);

    auto knob = [&](const IRECT& r, int p, const char* label) {
      return pGraphics->AttachControl(new IVKnobControl(r, p, label, knobStyle, true));
    };

    // ---- header: robot + chat + mute + preset ----
    mRobotCtrl = new RobotControl(IRECT(180, 8, 244, 78), kLimiterOn,
      [this]() { if (mChatCtrl) mChatCtrl->OnPoke(); });
    pGraphics->AttachControl(mRobotCtrl);
    mChatCtrl = new ChatControl(IRECT(252, 14, 664, 66), kChatMute);
    pGraphics->AttachControl(mChatCtrl);
    pGraphics->AttachControl(new LabeledToggleControl(IRECT(671, 24, 750, 54), kChatMute, Tr(kStrChat), Tr(kStrOn), Tr(kStrOff)));

    std::vector<WDL_String> presetNames;
    for (int i = 0; i < NPresets(); i++) presetNames.emplace_back(GetPresetName(i));
    mPresetCtrl = new PresetControl(IRECT(760, 14, 894, 66), presetNames,
                                    [this](int idx) { RestorePreset(idx); });
    pGraphics->AttachControl(mPresetCtrl);

    // ---- TRIGGER card ----
    pGraphics->AttachControl(new SegmentedControl(IRECT(22, 117, 186, 141), kMode, {Tr(kStrFree), Tr(kStrSync), Tr(kStrPoisson)}));
    IControl* kMin = knob(IRECT(24, 146, 100, 214), kIntervalMin, Tr(kStrMin));
    IControl* kMax = knob(IRECT(106, 146, 182, 214), kIntervalMax, Tr(kStrMax));
    IControl* grid = new CycleControl(IRECT(24, 166, 100, 190), kGrid, Tr(kStrGrid), {"1/4", "1/8", "1/16", "1/32", "1/8T", "1/16T"});
    pGraphics->AttachControl(grid);
    IControl* prob = knob(IRECT(106, 146, 182, 214), kProb, Tr(kStrProb));
    IControl* dens = knob(IRECT(24, 146, 100, 214), kDensity, Tr(kStrDensity));
    IControl* clus = knob(IRECT(106, 146, 182, 214), kCluster, Tr(kStrCluster));
    knob(IRECT(24, 222, 100, 286), kCooldown, Tr(kStrCooldown));
    knob(IRECT(106, 222, 182, 286), kMaxVoices, Tr(kStrVoices));
    pGraphics->AttachControl(new SeedTextControl(IRECT(59, 295, 107, 319), kSeed));
    pGraphics->AttachControl(new PaperButtonControl(IRECT(108, 295, 146, 319), Tr(kStrSeedRoll), Tr(kStrSeedRollTip), [this]() {
      if (!GetParam(kSeedLock)->Bool())
      {
        static std::mt19937 uiRand{std::random_device{}()};
        const int v = uiRand() % 100000;
        BeginInformHostOfParamChangeFromUI(kSeed);
        SendParameterValueFromUI(kSeed, GetParam(kSeed)->ToNormalized(v));
        EndInformHostOfParamChangeFromUI(kSeed);
        SendParameterValueFromDelegate(kSeed, GetParam(kSeed)->GetNormalized(), true);
      }
    }));
    pGraphics->AttachControl(new LabeledToggleControl(IRECT(150, 295, 186, 319), kSeedLock, "", Tr(kStrOff), Tr(kStrLck)));
    mModeGroups[0] = {kMin, kMax};
    mModeGroups[1] = {grid, prob};
    mModeGroups[2] = {dens, clus};
    mLastUIMode = -1;

    // ---- source enable switches + weight bars (four-way, gated) ----
    const int wIdx[4] = {kWeightNoise, kWeightCrackle, kWeightSample, kWeightTone};
    const int onIdx[4] = {kNoiseOn, kCrackleOn, kSampleOn, kToneOn};

    // ---- NOISE card ----
    pGraphics->AttachControl(new LabeledToggleControl(IRECT(300, 95, 344, 113), kNoiseOn, "", Tr(kStrOff), Tr(kStrOn)));
    pGraphics->AttachControl(new WeightBarControl(IRECT(222, 116, 342, 134), kWeightNoise, 0, wIdx, onIdx, kBlue));
    pGraphics->AttachControl(new CycleControl(IRECT(222, 140, 342, 160), kNoiseType, Tr(kStrType), {Tr(kStrWhite), Tr(kStrPink), Tr(kStrBrown), Tr(kStrRandom)}));
    knob(IRECT(218, 166, 282, 224), kNoiseCutMin, Tr(kStrCutMin));
    knob(IRECT(282, 166, 346, 224), kNoiseCutMax, Tr(kStrCutMax));
    knob(IRECT(218, 228, 282, 286), kNoiseDurMin, Tr(kStrLenMin));
    knob(IRECT(282, 228, 346, 286), kNoiseDurMax, Tr(kStrLenMax));
    knob(IRECT(218, 290, 282, 348), kNoiseGainMin, Tr(kStrGainMin));
    knob(IRECT(282, 290, 346, 348), kNoiseGainMax, Tr(kStrGainMax));
    pGraphics->AttachControl(new CardGateControl(IRECT(214, 114, 350, 368), kNoiseOn));

    // ---- CRACKLE card ----
    pGraphics->AttachControl(new LabeledToggleControl(IRECT(452, 95, 496, 113), kCrackleOn, "", Tr(kStrOff), Tr(kStrOn)));
    pGraphics->AttachControl(new WeightBarControl(IRECT(374, 116, 494, 134), kWeightCrackle, 1, wIdx, onIdx, kAmber));
    pGraphics->AttachControl(new CycleControl(IRECT(374, 140, 494, 160), kCrackleShape, Tr(kStrShape), {Tr(kStrExp), Tr(kStrLin), Tr(kStrTri), Tr(kStrRandom)}));
    knob(IRECT(370, 166, 434, 224), kCrackleDurMin, Tr(kStrLenMin));
    knob(IRECT(434, 166, 498, 224), kCrackleDurMax, Tr(kStrLenMax));
    knob(IRECT(370, 228, 434, 286), kCrackleGainMin, Tr(kStrGainMin));
    knob(IRECT(434, 228, 498, 286), kCrackleGainMax, Tr(kStrGainMax));
    knob(IRECT(402, 290, 466, 348), kPanSpread, Tr(kStrPanSpread));
    pGraphics->AttachControl(new CardGateControl(IRECT(366, 114, 502, 368), kCrackleOn));

    // ---- SAMPLE polaroid ----
    pGraphics->AttachControl(new LabeledToggleControl(IRECT(604, 95, 648, 113), kSampleOn, "", Tr(kStrOff), Tr(kStrOn)));
    pGraphics->AttachControl(new WeightBarControl(IRECT(526, 116, 646, 134), kWeightSample, 2, wIdx, onIdx, kCoral));
    mWaveCtrl = new WaveformControl(IRECT(526, 140, 646, 190),
      [this]() -> const sosorry::SampleData* { return PoolSample(mSelected); },
      [this]() { return std::make_pair(PoolRegionA(mSelected), PoolRegionB(mSelected)); },
      [this](double a, double b) { SetPoolRegion(mSelected, a, b); });
    pGraphics->AttachControl(mWaveCtrl);
    mPoolBarCtrl = new PoolBarControl(IRECT(526, 192, 646, 208),
      [this]() { return PoolSize(); },
      [this]() { return PoolSelected(); },
      [this](int i) { return PoolName(i); },
      [this](int i) { SelectPoolEntry(i); if (mWaveCtrl) mWaveCtrl->SetDirty(false); },
      [this]() { RemovePoolEntry(mSelected); if (mWaveCtrl) mWaveCtrl->SetDirty(false); });
    pGraphics->AttachControl(mPoolBarCtrl);
    knob(IRECT(524, 210, 588, 262), kPitchRange, Tr(kStrPitchRange));
    knob(IRECT(588, 210, 652, 262), kReverseProb, Tr(kStrReverse));
    knob(IRECT(524, 264, 588, 316), kSampleGainMin, Tr(kStrGainMin));
    knob(IRECT(588, 264, 652, 316), kSampleGainMax, Tr(kStrGainMax));
    pGraphics->AttachControl(new LabeledToggleControl(IRECT(526, 318, 588, 340), kRandomStart, Tr(kStrStart), Tr(kStrFull), Tr(kStrRnd)));
    pGraphics->AttachControl(new PaperButtonControl(IRECT(592, 318, 646, 340), Tr(kStrPlay), Tr(kStrPlayTip), [this]() { RequestAudition(); }));
    pGraphics->AttachControl(new CardGateControl(IRECT(518, 114, 654, 341), kSampleOn));
    pGraphics->AttachControl(new SampleLibraryControl(IRECT(526, 342, 584, 364),
      [this](int id) { return AddLibrarySample(id); }));
    pGraphics->AttachControl(new DropControl(IRECT(588, 342, 646, 364),
      [this](const char* path) { return AddSampleFile(path); }));

    // ---- TONE card ----
    pGraphics->AttachControl(new LabeledToggleControl(IRECT(756, 95, 800, 113), kToneOn, "", Tr(kStrOff), Tr(kStrOn)));
    pGraphics->AttachControl(new WeightBarControl(IRECT(678, 116, 798, 134), kWeightTone, 3, wIdx, onIdx, kGreen));
    pGraphics->AttachControl(new CycleControl(IRECT(678, 140, 798, 160), kToneWave, Tr(kStrWave), {Tr(kStrSine), Tr(kStrTriW), Tr(kStrSaw), Tr(kStrSqr), Tr(kStrPls), Tr(kStrRndW)}));
    pGraphics->AttachControl(new LabeledToggleControl(IRECT(678, 162, 737, 182), kTonePulse, Tr(kStrPulse), Tr(kStrOff), Tr(kStrOn)));
    IControl* edgeToggle = new LabeledToggleControl(IRECT(739, 162, 798, 182), kToneEdge, Tr(kStrEdge), Tr(kStrSoft), Tr(kStrHard));
    pGraphics->AttachControl(edgeToggle);
    IControl* scaleCycle = new CycleControl(IRECT(678, 184, 798, 200), kScalePreset, Tr(kStrScale),
      {Tr(kStrChrom), Tr(kStrMaj), Tr(kStrMinS), Tr(kStrPentP), Tr(kStrPentM), Tr(kStrBlues), Tr(kStrWhole), Tr(kStrHira), Tr(kStrCustom)});
    pGraphics->AttachControl(scaleCycle);
    IControl* keys = new KeyStripControl(IRECT(678, 204, 798, 224), kScaleMask, kScalePreset, kToneRoot);
    pGraphics->AttachControl(keys);
    IControl* rootCycle = new CycleControl(IRECT(678, 228, 736, 244), kToneRoot, Tr(kStrRoot),
      {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"});
    pGraphics->AttachControl(rootCycle);
    IControl* oct = new OctRangeControl(IRECT(740, 228, 798, 244), kToneOctLo, kToneOctHi);
    pGraphics->AttachControl(oct);
    IControl* follow = new LabeledToggleControl(IRECT(678, 184, 798, 200), kToneFollow, Tr(kStrFollow), Tr(kStrOff), Tr(kStrOn));
    pGraphics->AttachControl(follow);
    IControl* freqLabel = new FreqLabelControl(IRECT(678, 204, 798, 224));
    pGraphics->AttachControl(freqLabel);
    IControl* edgeLocked = new StaticLabelControl(IRECT(739, 162, 798, 182), Tr(kStrEdgeLocked));
    pGraphics->AttachControl(edgeLocked);
    mToneGroups[0] = {scaleCycle, keys, rootCycle, oct, edgeToggle};
    mToneGroups[1] = {follow, freqLabel, edgeLocked};
    mLastTonePulse = -1;
    knob(IRECT(676, 248, 738, 306), kToneLenMin, Tr(kStrLenMin));
    knob(IRECT(738, 248, 800, 306), kToneLenMax, Tr(kStrLenMax));
    knob(IRECT(676, 308, 738, 366), kToneGainMin, Tr(kStrGainMin));
    knob(IRECT(738, 308, 800, 366), kToneGainMax, Tr(kStrGainMax));
    pGraphics->AttachControl(new CardGateControl(IRECT(670, 114, 806, 368), kToneOn));

    // ---- OUTPUT strip ----
    knob(IRECT(826, 112, 894, 176), kMix, Tr(kStrMix));
    knob(IRECT(826, 294, 894, 343), kDrive, Tr(kStrDrive));

    knob(IRECT(826, 178, 894, 242), kGain, Tr(kStrGain));
    pGraphics->AttachControl(new LabeledToggleControl(IRECT(832, 255, 888, 280), kLimiterOn, "", Tr(kStrLimiter), Tr(kStrLimiter)));
    pGraphics->AttachControl(new SafeStampControl(IRECT(828, 341, 892, 369), kLimiterOn));

    mTimelineCtrl = new TimelineControl(IRECT(24, 383, 886, 434), kMode, kGrid, bpmFunc);
    pGraphics->AttachControl(mTimelineCtrl);

    mDiceCtrl = new DiceControl(IRECT(22, 329, 90, 354), [this]() { RollDice(); });
    pGraphics->AttachControl(mDiceCtrl);
    mUndoCtrl = pGraphics->AttachControl(new PaperButtonControl(IRECT(94, 329, 138, 354), Tr(kStrUndoLabel), Tr(kStrUndoTip), [this]() { UndoRoll(); }));
    mRedoCtrl = pGraphics->AttachControl(new PaperButtonControl(IRECT(142, 329, 186, 354), Tr(kStrRedoLabel), Tr(kStrRedoTip), [this]() { RedoRoll(); }));
    UpdateRollButtons();

    auto* languageSwitch = pGraphics->AttachControl(new SegmentedControl(IRECT(730, 456, 804, 476), kLang, {"EN", Tr(kStrLangZh)},
      [](int lang) {
#ifdef OS_WIN
        WriteEditorPreference(L"Language", lang);
#endif
      }));
#ifdef OS_WIN
    pGraphics->AttachControl(new ZoomControl(IRECT(810, 456, 886, 476),
      [](float scale) { WriteEditorPreference(L"ZoomPermille", static_cast<int>(std::lround(scale * 1000.f))); }));
    pGraphics->AssignParamNameToolTips();
#endif
    languageSwitch->SetTooltip(Tr(kStrLanguageTip));
    SendCurrentParamValuesFromDelegate();
    UpdateEditorVisibility(*pGraphics);
  };
#endif
}

#if IPLUG_DSP
void SoSorry::OnReset()
{
  mWetL.Resize(GetBlockSize());
  mWetR.Resize(GetBlockSize());
  mSampleCounter = 0;
  mActiveSeed = GetParam(kSeed)->Int();
  mRNG.Seed(static_cast<uint64_t>(mActiveSeed));
  mVoiceRNG.Seed(static_cast<uint64_t>(mActiveSeed) ^ 0x5053524E44564F53ULL);
  mScheduler.Reset();
  mPool.Reset();
}

void SoSorry::TriggerVoice(const TriggerEvent& ev, double sr)
{
  VoiceSpec spec;
  spec.type = ev.type;
  const double spread = GetParam(kPanSpread)->Value() / 100.0;
  spec.pan = static_cast<float>(mVoiceRNG.Range(-1.0, 1.0) * spread);

  if (ev.type == EEventType::Noise)
  {
    spec.duration = mVoiceRNG.Range(GetParam(kNoiseDurMin)->Value(), GetParam(kNoiseDurMax)->Value()) * 0.001;
    spec.gain = static_cast<float>(DBToAmp(mVoiceRNG.Range(GetParam(kNoiseGainMin)->Value(), GetParam(kNoiseGainMax)->Value())));
    const double lo = std::max(GetParam(kNoiseCutMin)->Value(), 20.0);
    const double hi = std::max(GetParam(kNoiseCutMax)->Value(), lo);
    spec.cutoff = static_cast<float>(std::exp(mVoiceRNG.Range(std::log(lo), std::log(hi))));
    const int nt = GetParam(kNoiseType)->Int();
    spec.noiseType = (nt == 3) ? mVoiceRNG.Int(3) : nt;
  }
  else if (ev.type == EEventType::Crackle)
  {
    spec.duration = mVoiceRNG.Range(GetParam(kCrackleDurMin)->Value(), GetParam(kCrackleDurMax)->Value()) * 0.001;
    spec.gain = static_cast<float>(DBToAmp(mVoiceRNG.Range(GetParam(kCrackleGainMin)->Value(), GetParam(kCrackleGainMax)->Value())));
    const int sh = GetParam(kCrackleShape)->Int();
    spec.shape = (sh == 3) ? mVoiceRNG.Int(3) : sh;
  }
  else if (ev.type == EEventType::Sample)
  {
    // uniform random pick from the pool; region bounds the playback span
    if (!mAudioPool || mAudioPool->Empty()) return;
    const auto& e = mAudioPool->entries[mVoiceRNG.Int(mAudioPool->Size())];
    spec.sample = e.data.get();
    const double range = GetParam(kPitchRange)->Value();
    const double semis = mVoiceRNG.Range(-range, range);
    spec.rate = e.data->sampleRate / sr * std::pow(2.0, semis / 12.0);
    spec.reverse = mVoiceRNG.Uniform() < GetParam(kReverseProb)->Value() * 0.01;
    const double span = std::max(e.b - e.a, 0.0);
    spec.startFrac = GetParam(kRandomStart)->Bool() ? e.a + mVoiceRNG.Range(0.0, span * 0.6) : e.a;
    spec.endFrac = e.b;
    spec.gain = static_cast<float>(DBToAmp(mVoiceRNG.Range(GetParam(kSampleGainMin)->Value(), GetParam(kSampleGainMax)->Value())));
    spec.duration = e.data->nFrames / e.data->sampleRate;
  }
  else // Tone
  {
    const bool pulse = GetParam(kTonePulse)->Bool();
    int wave = GetParam(kToneWave)->Int();
    if (wave == 5) wave = mVoiceRNG.Int(5);
    if (pulse && wave > 1) wave = mVoiceRNG.Int(2); // pulse style: sine / square only
    spec.toneWave = wave;

    const double lmin = GetParam(kToneLenMin)->Value();
    const double lmax = GetParam(kToneLenMax)->Value();
    double ms = mVoiceRNG.Range(std::min(lmin, lmax), std::max(lmin, lmax));
    if (pulse) ms = std::min(std::max(ms, 1.0), 15.0);
    spec.duration = ms * 0.001;

    if (pulse && !GetParam(kToneFollow)->Bool())
    {
      spec.freq = std::exp(mVoiceRNG.Range(std::log(500.0), std::log(10000.0)));
    }
    else
    {
      int mask = GetParam(kScaleMask)->Int();
      const int preset = GetParam(kScalePreset)->Int();
      if (preset != kScaleCustom) mask = ScalePresetMask(preset);
      int notes[128];
      const int n = BuildNoteList(mask, GetParam(kToneRoot)->Int(),
                                  GetParam(kToneOctLo)->Int(), GetParam(kToneOctHi)->Int(),
                                  notes, 128);
      spec.freq = NoteToFreq(notes[mVoiceRNG.Int(std::max(n, 1))]);
    }

    spec.hardEdge = pulse || GetParam(kToneEdge)->Bool();
    spec.gain = static_cast<float>(DBToAmp(mVoiceRNG.Range(GetParam(kToneGainMin)->Value(), GetParam(kToneGainMax)->Value())));
    if (pulse) // extreme stereo ping-pong, independent of pan spread
      spec.pan = static_cast<float>((mVoiceRNG.Uniform() < 0.5 ? -1.0 : 1.0) * mVoiceRNG.Range(0.8, 1.0));
  }

  mPool.Trigger(spec, sr, GetParam(kMaxVoices)->Int(), mVoiceRNG.Next());
}

void SoSorry::ProcessBlock(sample** inputs, sample** outputs, int nFrames)
{
  const double sr = GetSampleRate();
  const int nChans = NOutChansConnected();

  // bypass: bit-transparent passthrough (VST3 wrapper also handles this;
  // guard here covers APP and any host path that reaches ProcessBlock)
  if (GetBypassed())
  {
    for (int c = 0; c < nChans; c++)
      memcpy(outputs[c], inputs[c], nFrames * sizeof(sample));
    return;
  }

  // adopt new pool snapshots; retire old ones until no voice references them
  const SamplePool* incoming = nullptr;
  while (mRetiredCount < kRetiredPoolCapacity && mSampleToAudio.Pop(incoming))
  {
    if (mAudioPool)
      mRetiredPools[mRetiredCount++] = mAudioPool;
    mAudioPool = incoming;
  }
  for (int i = 0; i < mRetiredCount;)
  {
    if (!mPool.IsPoolInUse(mRetiredPools[i]) && mSampleToUI.Push(mRetiredPools[i]))
    {
      mRetiredPools[i] = mRetiredPools[--mRetiredCount];
      mRetiredPools[mRetiredCount] = nullptr;
    }
    else i++;
  }

  // audition requests from the UI (play selected entry's region, no random)
  int auditionIndex = -1;
  while (mAuditionReq.Pop(auditionIndex))
  {
    if (mAudioPool && auditionIndex >= 0 && auditionIndex < mAudioPool->Size())
    {
      const auto& e = mAudioPool->entries[auditionIndex];
      VoiceSpec spec;
      spec.type = EEventType::Sample;
      spec.sample = e.data.get();
      spec.rate = e.data->sampleRate / sr;
      spec.startFrac = e.a;
      spec.endFrac = e.b;
      spec.gain = 0.8f;
      spec.pan = 0.f;
      spec.duration = e.data->nFrames / e.data->sampleRate;
      mPool.Trigger(spec, sr, GetParam(kMaxVoices)->Int(), 0x53535259ULL);
      mEventsToUI.Push(2);
    }
  }

  // reseed on the fly when the seed parameter changes (dice / automation)
  const int seed = GetParam(kSeed)->Int();
  if (seed != mActiveSeed)
  {
    mActiveSeed = seed;
    mRNG.Seed(static_cast<uint64_t>(seed));
    mVoiceRNG.Seed(static_cast<uint64_t>(seed) ^ 0x5053524E44564F53ULL);
    mScheduler.Reset();
  }

  // gather settings
  mSettings.mode = static_cast<ETriggerMode>(GetParam(kMode)->Int());
  mSettings.intervalMin = GetParam(kIntervalMin)->Value() * 0.001;
  mSettings.intervalMax = GetParam(kIntervalMax)->Value() * 0.001;
  mSettings.gridBeats = kGridBeats[GetParam(kGrid)->Int()];
  mSettings.prob = GetParam(kProb)->Value() * 0.01;
  mSettings.density = GetParam(kDensity)->Value();
  mSettings.cluster = GetParam(kCluster)->Value() * 0.01;
  mSettings.cooldown = GetParam(kCooldown)->Value() * 0.001;
  mSettings.weights[0] = GetParam(kWeightNoise)->Value();
  mSettings.weights[1] = GetParam(kWeightCrackle)->Value();
  mSettings.weights[2] = GetParam(kWeightSample)->Value();
  mSettings.weights[3] = GetParam(kWeightTone)->Value();
  mSettings.typeEnabled[0] = GetParam(kNoiseOn)->Bool();
  mSettings.typeEnabled[1] = GetParam(kCrackleOn)->Bool();
  mSettings.typeEnabled[2] = GetParam(kSampleOn)->Bool() && mAudioPool && !mAudioPool->Empty();
  mSettings.typeEnabled[3] = GetParam(kToneOn)->Bool();

  TransportInfo transport;
  transport.bpm = GetTempo();
  transport.ppqPos = GetPPQPos();
  transport.running = GetTransportIsRunning();

  TriggerEvent events[Scheduler::kMaxEventsPerBlock];
  int nEvents = 0;
  const double blockStart = static_cast<double>(mSampleCounter);
  mScheduler.Generate(blockStart, nFrames, sr, mSettings, transport, mRNG,
                      events, Scheduler::kMaxEventsPerBlock, nEvents);

  // render voices sample-accurately: split the block at event offsets
  float* wetL = mWetL.Get();
  float* wetR = mWetR.Get();
  memset(wetL, 0, nFrames * sizeof(float));
  memset(wetR, 0, nFrames * sizeof(float));

  int prev = 0;
  for (int e = 0; e < nEvents; e++)
  {
    const int off = std::min(std::max(events[e].offset, 0), nFrames);
    if (off > prev)
      mPool.Render(wetL + prev, wetR + prev, off - prev);
    TriggerVoice(events[e], sr);
    mEventsToUI.Push(static_cast<int>(events[e].type));
    prev = off;
  }
  if (prev < nFrames)
    mPool.Render(wetL + prev, wetR + prev, nFrames - prev);

  // output: dry passthrough + event mix, gain, optional tanh limiter
  const double mix = GetParam(kMix)->Value() * 0.01;
  const double gain = DBToAmp(GetParam(kGain)->Value());
  const bool limit = GetParam(kLimiterOn)->Bool();
  const double drive = GetParam(kDrive)->Value();
  const double norm = 1.0 / std::tanh(drive);

  for (int s = 0; s < nFrames; s++)
  {
    for (int c = 0; c < nChans; c++)
    {
      const double wet = (c == 0 ? wetL[s] : wetR[s]) * mix;
      double y = (inputs[c][s] + wet) * gain;
      if (limit)
        y = std::tanh(drive * y) * norm;
      outputs[c][s] = y;
    }
  }

  mSampleCounter += nFrames;
}
#endif

// ---- sample pool lifecycle & state (main thread) ----

void SoSorry::PushPoolToAudio()
{
#if IPLUG_EDITOR
  mLastPoolSig = -1;
#endif
  auto pool = std::make_unique<sosorry::SamplePool>();
  for (const auto& e : mUIPool)
  {
    sosorry::SamplePool::Entry pe;
    pe.data = e.data;
    pe.a = e.a;
    pe.b = e.b;
    pe.name = e.name;
    pool->entries.push_back(std::move(pe));
  }
  mPendingPool = std::move(pool);
  FlushPoolToAudio();
}

void SoSorry::FlushPoolToAudio()
{
  // Keep the latest UI snapshot until the audio thread has room for it.
  if (mPendingPool && mSampleToAudio.Push(mPendingPool.get()))
    mPendingPool.release();
}

bool SoSorry::AppendPoolEntry(std::shared_ptr<SampleData> sample, const char* name)
{
  if (PoolSize() >= kMaxPoolEntries || !sample || !sample->Valid()) return false;
  double total = sample->nFrames / sample->sampleRate;
  if (total > kMaxEntrySec) return false;
  for (const auto& e : mUIPool) total += e.data->nFrames / e.data->sampleRate;
  if (total > kMaxPoolSec) return false;

  mUIPool.push_back({std::move(sample), 0.0, 1.0, name});
  mSelected = PoolSize() - 1;
  PushPoolToAudio();
  return true;
}

bool SoSorry::AddSampleFile(const char* path)
{
  if (PoolSize() >= kMaxPoolEntries || !path || !*path) return false;
  std::shared_ptr<SampleData> sample(DecodeAudioFile(path));
  if (!sample) return false;
  const auto name = std::filesystem::u8path(path).filename().u8string();
  return AppendPoolEntry(std::move(sample), name.c_str());
}

#if IPLUG_EDITOR
bool SoSorry::AddLibrarySample(int id)
{
  if (PoolSize() >= kMaxPoolEntries) return false;
  for (const auto& entry : kLibrarySamples)
  {
    if (entry.id != id) continue;
    if (id == 0)
    {
      auto builtin = std::shared_ptr<SampleData>(const_cast<SampleData*>(GetBuiltinSample()), [](SampleData*) {});
      return AppendPoolEntry(std::move(builtin), entry.name);
    }
#ifdef OS_WIN
    const HRSRC resource = FindResourceW(gHINSTANCE, MAKEINTRESOURCEW(id), MAKEINTRESOURCEW(10)); // RT_RCDATA
    if (!resource) return false;
    const HGLOBAL buffer = LoadResource(gHINSTANCE, resource);
    const void* bytes = buffer ? LockResource(buffer) : nullptr;
    const auto size = SizeofResource(gHINSTANCE, resource);
    return AppendPoolEntry(std::shared_ptr<SampleData>(DecodeWaveMemory(bytes, size)), entry.name);
#endif
  }
  return false;
}
#endif

void SoSorry::RemovePoolEntry(int idx)
{
  if (idx < 0 || idx >= PoolSize()) return;
  mUIPool.erase(mUIPool.begin() + idx);
  mSelected = std::min(mSelected, std::max(PoolSize() - 1, 0));
  PushPoolToAudio();
}

void SoSorry::SetPoolRegion(int idx, double a, double b)
{
  if (idx < 0 || idx >= PoolSize()) return;
  mUIPool[idx].a = std::min(std::max(a, 0.0), 1.0);
  mUIPool[idx].b = std::min(std::max(b, mUIPool[idx].a + 0.01), 1.0);
  PushPoolToAudio();
}

void SoSorry::SelectPoolEntry(int idx)
{
  mSelected = std::min(std::max(idx, 0), std::max(PoolSize() - 1, 0));
}

const sosorry::SampleData* SoSorry::PoolSample(int idx) const
{
  if (idx < 0 || idx >= PoolSize()) return nullptr;
  return mUIPool[idx].data.get();
}

const char* SoSorry::PoolName(int idx) const
{
  if (idx < 0 || idx >= PoolSize()) return "";
  return mUIPool[idx].name.c_str();
}

double SoSorry::PoolRegionA(int idx) const
{
  if (idx < 0 || idx >= PoolSize()) return 0.0;
  return mUIPool[idx].a;
}

double SoSorry::PoolRegionB(int idx) const
{
  if (idx < 0 || idx >= PoolSize()) return 1.0;
  return mUIPool[idx].b;
}

#if IPLUG_EDITOR

SoSorry::RollSnapshot SoSorry::CaptureRollSnapshot() const
{
  RollSnapshot values{};
  for (int i = 0; i < kNumParams; ++i)
    if (IsSoundParameter(i)) values[i] = GetParam(i)->GetNormalized();
  return values;
}

void SoSorry::ApplyRollSnapshot(const RollSnapshot& values)
{
  for (int i = 0; i < kNumParams; ++i)
  {
    if (!IsSoundParameter(i) || values[i] == GetParam(i)->GetNormalized()) continue;
    BeginInformHostOfParamChangeFromUI(i);
    SendParameterValueFromUI(i, values[i]);
    EndInformHostOfParamChangeFromUI(i);
  }
  SendCurrentParamValuesFromDelegate();
  if (auto* graphics = GetUI())
  {
    UpdateEditorVisibility(*graphics);
    graphics->SetAllControlsDirty();
  }
}

void SoSorry::RollDice()
{
  const auto before = CaptureRollSnapshot();
  std::mt19937 rng{std::random_device{}()};
  auto U = [&](double a, double b) { return std::uniform_real_distribution<double>(a, b)(rng); };
  RollSnapshot v{};
  for (int i = 0; i < NParams(); i++)
  {
    if (!IsSoundParameter(i)) continue;
    IParam* p = GetParam(i);
    double x = U(p->GetMin(), p->GetMax());
    if (p->Type() == IParam::kTypeBool) x = U(0, 1) < 0.5 ? 0.0 : 1.0;
    else if (p->Type() == IParam::kTypeEnum || p->Type() == IParam::kTypeInt) x = std::floor(x + 0.5);
    v[i] = x;
  }

  // safety rails: loud-but-safe, always audible, never dead
  v[kLimiterOn] = 1;
  v[kGain] = std::min(v[kGain], 6.0);
  v[kDrive] = std::min(std::max(v[kDrive], 1.0), 2.5);
  v[kMix] = std::max(v[kMix], 40.0);
  const int mode = (int)v[kMode];
  if (mode == 0) { v[kIntervalMax] = std::min(v[kIntervalMax], 2000.0); v[kIntervalMin] = std::min(v[kIntervalMin], v[kIntervalMax]); }
  else if (mode == 1) v[kProb] = std::max(v[kProb], 25.0);
  else v[kDensity] = std::max(v[kDensity], 0.5);
  if (v[kWeightNoise] * v[kNoiseOn] + v[kWeightCrackle] * v[kCrackleOn] +
      v[kWeightSample] * v[kSampleOn] + v[kWeightTone] * v[kToneOn] <= 0)
  {
    v[kNoiseOn] = 1;
    v[kWeightNoise] = 40;
  }
  v[kSeedLock] = GetParam(kSeedLock)->Value();
  v[kSeed] = GetParam(kSeedLock)->Bool() ? GetParam(kSeed)->Value() : std::floor(U(0, 100000));
  if ((int)v[kScaleMask] == 0) v[kScaleMask] = ScalePresetMask(kScaleMinor);
  auto order = [&](int a, int b) { if (v[a] > v[b]) std::swap(v[a], v[b]); };
  order(kToneOctLo, kToneOctHi);
  order(kToneLenMin, kToneLenMax); order(kToneGainMin, kToneGainMax);
  order(kNoiseCutMin, kNoiseCutMax); order(kNoiseDurMin, kNoiseDurMax); order(kNoiseGainMin, kNoiseGainMax);
  order(kCrackleDurMin, kCrackleDurMax); order(kCrackleGainMin, kCrackleGainMax);
  order(kSampleGainMin, kSampleGainMax);

  for (int i = 0; i < kNumParams; ++i)
    if (IsSoundParameter(i)) v[i] = GetParam(i)->ToNormalized(v[i]);
  ApplyRollSnapshot(v);
  mRollHistory.resize(mRollCursor);
  if (mRollHistory.size() == kRollHistoryLimit)
    mRollHistory.erase(mRollHistory.begin());
  mRollHistory.push_back({before, CaptureRollSnapshot()});
  mRollCursor = mRollHistory.size();
  UpdateRollButtons();

  if (mChatCtrl) mChatCtrl->OnDice();
  if (mRobotCtrl) mRobotCtrl->OnEvent(2);
}

void SoSorry::UndoRoll()
{
  if (mRollCursor == 0) return;
  ApplyRollSnapshot(mRollHistory[--mRollCursor].before);
  UpdateRollButtons();
}

void SoSorry::RedoRoll()
{
  if (mRollCursor == mRollHistory.size()) return;
  ApplyRollSnapshot(mRollHistory[mRollCursor++].after);
  UpdateRollButtons();
}

void SoSorry::UpdateRollButtons()
{
  if (mUndoCtrl) mUndoCtrl->SetDisabled(mRollCursor == 0);
  if (mRedoCtrl) mRedoCtrl->SetDisabled(mRollCursor == mRollHistory.size());
}

bool SoSorry::OnHostRequestingAboutBox()
{
  auto* graphics = GetUI();
  if (!graphics) return false;
  graphics->ShowMessageBox(PLUG_NAME " " PLUG_VERSION_STR "\n" PLUG_MFR
                           "\nDeveloped by " PLUG_AUTHOR "\n\n" PLUG_COPYRIGHT_STR
                           "\nMIT License", PLUG_NAME, kMB_OK);
  return true;
}

bool SoSorry::OnHostRequestingProductHelp()
{
  auto* graphics = GetUI();
  if (!graphics) return false;
  graphics->ShowMessageBox(PLUG_NAME " " PLUG_VERSION_STR "\n" PLUG_MFR
                           "\nDeveloped by " PLUG_AUTHOR "\n\nManual: " PLUG_URL_STR,
                           PLUG_NAME, kMB_OK);
  return true;
}

void SoSorry::OnUIClose()
{
  // IGraphics destroys all attached controls on close; the host may keep
  // firing OnIdle afterwards, so drop our raw pointers to avoid use-after-free.
  mRobotCtrl = nullptr;
  mChatCtrl = nullptr;
  mTimelineCtrl = nullptr;
  mWaveCtrl = nullptr;
  mPoolBarCtrl = nullptr;
  mPresetCtrl = nullptr;
  mDiceCtrl = nullptr;
  mUndoCtrl = nullptr;
  mRedoCtrl = nullptr;
  for (auto& g : mModeGroups)
    g.clear();
  for (auto& g : mToneGroups)
    g.clear();
  mLastUIMode = -1;
  mLastTonePulse = -1;
  mLastLang = -1;
  mResizerAttached = false;
}

void SoSorry::UpdateEditorVisibility(IGraphics& graphics)
{
  const int mode = GetParam(kMode)->Int();
  const int pulse = GetParam(kTonePulse)->Bool() ? 1 : 0;

  if (mode == mLastUIMode && pulse == mLastTonePulse)
    return;

  for (int i = 0; i < 3; ++i)
    for (auto* control : mModeGroups[i]) control->Hide(i != mode);
  for (int i = 0; i < 2; ++i)
    for (auto* control : mToneGroups[i]) control->Hide(i != pulse);

  mLastUIMode = mode;
  mLastTonePulse = pulse;
  graphics.SetAllControlsDirty();
}

#ifdef OS_WIN
namespace {
float GetEditorZoom(int width, int height, float dpi)
{
  const float widthScale = width / (PLUG_WIDTH * dpi);
  const float heightScale = height / (PLUG_HEIGHT * dpi);
  return std::clamp(std::min(widthScale, heightScale), kMinZoom, kMaxZoom);
}
}

bool SoSorry::ConstrainEditorResize(int& width, int& height) const
{
  if (width == PLUG_WIDTH && height == PLUG_HEIGHT)
    return true; // IGraphics also calls this with the unscaled design size.
  const auto* graphics = GetUI();
  const float dpi = graphics ? graphics->GetPlatformWindowScale() : 1.f;
  const float zoom = GetEditorZoom(width, height, dpi);
  const int w = static_cast<int>(std::lround(PLUG_WIDTH * dpi * zoom));
  const int h = static_cast<int>(std::lround(PLUG_HEIGHT * dpi * zoom));
  const bool unchanged = std::abs(w - width) <= 2 && std::abs(h - height) <= 2;
  if (!unchanged)
  {
    width = w;
    height = h;
  }
  return unchanged;
}

void SoSorry::OnParentWindowResize(int width, int height)
{
  auto* graphics = GetUI();
  if (!graphics || width <= 0 || height <= 0)
    return;

  const float dpi = graphics->GetPlatformWindowScale();
  SetEditorSize(width, height);
  if (std::abs(width - graphics->WindowWidth() * dpi) <= 2.f &&
      std::abs(height - graphics->WindowHeight() * dpi) <= 2.f)
    return;

  graphics->Resize(PLUG_WIDTH, PLUG_HEIGHT, GetEditorZoom(width, height, dpi), false);
}
#endif
#endif // IPLUG_EDITOR

void SoSorry::OnIdle()
{
  // free pool snapshots retired by the audio thread (never freed on audio thread)
  const sosorry::SamplePool* p = nullptr;
  while (mSampleToUI.Pop(p))
    delete p;
  FlushPoolToAudio();

#if IPLUG_EDITOR
  if (GetUI()) // controls only exist while the editor is open
  {
    // language change (toggle or host automation): rebuild all baked labels
    if (GetParam(kLang)->Int() != mLastLang)
    {
      GetUI()->RemoveControls(0);
      mResizerAttached = false;
      mLayoutFunc(GetUI());
    }

    if (mPresetCtrl)
      mPresetCtrl->SetCurrent(GetCurrentPresetIdx());

    // Trigger and tone subgroups follow their parameters.
    UpdateEditorVisibility(*GetUI());
    if (mDiceCtrl) mDiceCtrl->Tick();
    if (mWaveCtrl) mWaveCtrl->Tick();
    // drive persona controls from the audio-thread event queue
    int type = 0;
    while (mEventsToUI.Pop(type))
    {
      if (mRobotCtrl) mRobotCtrl->OnEvent(type);
      if (mChatCtrl) mChatCtrl->OnEvent(type);
      if (mTimelineCtrl) mTimelineCtrl->PushEvent(type);
      if (mWaveCtrl) mWaveCtrl->OnEvent(type);
    }

    // ~30 fps repaint of animated controls (idle runs at PLUG_FPS)
    if (++mIdleTick % 2 == 0)
    {
      if (mRobotCtrl) mRobotCtrl->SetDirty(false);
      if (mTimelineCtrl) mTimelineCtrl->SetDirty(false);
    }

    // pool bar / waveform follow pool edits and host state recall
    const int poolSig = PoolSize() * 1000 + mSelected;
    if (poolSig != mLastPoolSig)
    {
      mLastPoolSig = poolSig;
      if (mPoolBarCtrl) mPoolBarCtrl->SetDirty(false);
      if (mWaveCtrl) mWaveCtrl->SetDirty(false);
    }

  }
#endif
}

bool SoSorry::SerializeState(IByteChunk& chunk) const
{
  chunk.Put(&kStateMagic);
  chunk.Put(&kStateVersion);
  const int nParams = NParams();
  chunk.Put(&nParams);
  SerializeParams(chunk);
  // pool chunk: count + per-entry metadata + 16-bit PCM (half the float size)
  chunk.Put(&kPoolChunkMagic);
  chunk.Put(&kPoolChunkVersion);
  const int n = PoolSize();
  chunk.Put(&n);
  for (int i = 0; i < n; i++)
  {
    const auto& e = mUIPool[i];
    const int nameLen = static_cast<int>(e.name.size());
    chunk.Put(&nameLen);
    chunk.PutBytes(e.name.data(), nameLen);
    chunk.Put(&e.data->nFrames);
    chunk.Put(&e.data->nChannels);
    chunk.Put(&e.data->sampleRate);
    chunk.Put(&e.a);
    chunk.Put(&e.b);
    for (int c = 0; c < e.data->nChannels; c++)
      for (int f = 0; f < e.data->nFrames; f++)
      {
        const float v = std::min(std::max(e.data->ch[c][f], -1.f), 1.f);
        // 32768 scale on both directions so 16-bit roundtrips are idempotent
        const float q = std::min(std::max(roundf(v * 32768.f), -32768.f), 32767.f);
        const int16_t qi = static_cast<int16_t>(q);
        chunk.Put(&qi);
      }
  }
  return true;
}

int SoSorry::UnserializeState(const IByteChunk& chunk, int startPos)
{
  // Factory preset chunks and saved projects have distinct headers.
  int magic = 0, ver = 0, nParams = 0;
  int pos = chunk.Get(&magic, startPos);
  if (pos < 0) return -1;

  if (magic == kFactoryPresetMagic)
  {
    if (chunk.Size() - pos != kNumParams * static_cast<int>(sizeof(double))) return -1;
    std::array<double, kNumParams> values{};
    for (double& value : values)
    {
      pos = chunk.Get(&value, pos);
      if (pos < 0 || !std::isfinite(value)) return -1;
    }

    ENTER_PARAMS_MUTEX
    for (int i = 0; i < kNumParams; ++i)
      if (IsSoundParameter(i)) GetParam(i)->Set(values[i]);
    OnParamReset(kPresetRecall);
    LEAVE_PARAMS_MUTEX
    return pos;
  }

  pos = chunk.Get(&ver, pos);
  pos = chunk.Get(&nParams, pos);
  if (pos < 0 || magic != kStateMagic)
    return -1;
  if (ver == kStateVersionV1 && nParams == kNumParamsV1)
  {
    // v1 project: 37 params, v1.1 additions keep their defaults
    for (int i = 0; i < kNumParamsV1; i++)
    {
      double v = 0.0;
      pos = chunk.Get(&v, pos);
      if (pos < 0) return -1;
      GetParam(i)->Set(v);
    }
  }
  else if (ver == kStateVersion && nParams == NParams())
  {
    pos = UnserializeParams(chunk, pos);
    if (pos < 0) return -1;
  }
  else
    return -1;

  if (chunk.Size() - pos < static_cast<int>(sizeof(int)))
    return pos;

  int sMagic = 0;
  int p2 = chunk.Get(&sMagic, pos);
  if (p2 <= pos)
    return pos;

  auto readEntry = [&](int p, UIEntry& e) -> int {
    int nameLen = 0, nFrames = 0, nCh = 0;
    double sr = 0.0, a = 0.0, b = 1.0;
    p = chunk.Get(&nameLen, p);
    if (p < 0 || nameLen < 0 || nameLen > 256 || chunk.Size() - p < nameLen) return -1;
    e.name.assign(reinterpret_cast<const char*>(chunk.GetData()) + p, nameLen);
    p += nameLen;
    p = chunk.Get(&nFrames, p);
    p = chunk.Get(&nCh, p);
    p = chunk.Get(&sr, p);
    p = chunk.Get(&a, p);
    p = chunk.Get(&b, p);
    if (p < 0 || nFrames < 8 || nCh < 1 || nCh > 2 || sr < 1000.0 || sr > 384000.0 ||
        nFrames / sr > kMaxEntrySec + 0.001 || a < 0.0 || b > 1.0 || b <= a)
      return -1;
    if (chunk.Size() - p < nFrames * nCh * static_cast<int>(sizeof(int16_t))) return -1;
    auto s = std::make_shared<sosorry::SampleData>();
    s->nFrames = nFrames;
    s->nChannels = nCh;
    s->sampleRate = sr;
    for (int c = 0; c < nCh; c++)
    {
      s->ch[c].resize(nFrames);
      for (int f = 0; f < nFrames; f++)
      {
        int16_t q = 0;
        p = chunk.Get(&q, p);
        s->ch[c][f] = q * (1.f / 32768.f);
      }
    }
    e.data = s;
    e.a = a;
    e.b = b;
    return p;
  };

  if (sMagic == kPoolChunkMagic)
  {
    int pVer = 0, n = 0;
    p2 = chunk.Get(&pVer, p2);
    p2 = chunk.Get(&n, p2);
    if (p2 < 0 || pVer != kPoolChunkVersion || n < 0 || n > kMaxPoolEntries)
      return pos;
    std::vector<UIEntry> pool;
    double total = 0.0;
    for (int i = 0; i < n; i++)
    {
      UIEntry e;
      p2 = readEntry(p2, e);
      if (p2 < 0) return pos;
      total += e.data->nFrames / e.data->sampleRate;
      pool.push_back(std::move(e));
    }
    if (total > kMaxPoolSec + 0.001) return pos;
    mUIPool = std::move(pool);
    mSelected = 0;
    PushPoolToAudio();
    return p2;
  }

  if (sMagic == kSampleChunkMagic)
  {
    // v1 project: single float32 user sample becomes a one-entry pool
    int sVer = 0, nFrames = 0, nCh = 0;
    double sr = 0.0;
    p2 = chunk.Get(&sVer, p2);
    p2 = chunk.Get(&nFrames, p2);
    p2 = chunk.Get(&nCh, p2);
    p2 = chunk.Get(&sr, p2);
    if (p2 < 0 || sVer != kSampleChunkVersion || nFrames < 8 || nFrames > 16 * 1024 * 1024 ||
        nCh < 1 || nCh > 2 || sr < 1000.0 || sr > 384000.0)
      return pos;
    if (chunk.Size() - p2 < nFrames * nCh * static_cast<int>(sizeof(float)))
      return pos;
    UIEntry e;
    e.name = "user sample";
    auto s = std::make_shared<sosorry::SampleData>();
    s->nFrames = nFrames;
    s->nChannels = nCh;
    s->sampleRate = sr;
    for (int c = 0; c < nCh; c++)
    {
      s->ch[c].resize(nFrames);
      p2 = chunk.GetBytes(s->ch[c].data(), nFrames * static_cast<int>(sizeof(float)), p2);
    }
    e.data = s;
    mUIPool.push_back(std::move(e));
    mSelected = PoolSize() - 1;
    PushPoolToAudio();
    return p2;
  }

  return pos; // state without a pool chunk
}
