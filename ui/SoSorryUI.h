#pragma once
// SoSorry UI: analog-collage skin (v4). All parameter labels use standard
// audio terms; the AI persona lives in the robot / chat / token timeline.
// Decorative textures are procedurally generated (license-free); fonts are OFL.

#include "IControl.h"
#include "IControls.h"
#ifdef OS_WIN
#include "ICornerResizerControl.h"
#endif
#include "../dsp/Sample.h"
#include "../dsp/Scale.h"

#include <algorithm>
#include <chrono>
#include <functional>
#include <string>
#include <vector>
#include <utility>
#include <cstdio>
#include <cmath>

BEGIN_IPLUG_NAMESPACE
BEGIN_IGRAPHICS_NAMESPACE

namespace ssui
{
#include "Strings.h"
// palette (fixed artwork colors, like a printed collage)
static const IColor kPaper(255, 236, 227, 207);
static const IColor kCard(255, 247, 242, 230);
static const IColor kInk(255, 43, 38, 32);
static const IColor kInkSoft(255, 138, 127, 106);
static const IColor kCoral(255, 200, 69, 44);
static const IColor kBlue(255, 91, 141, 214);
static const IColor kAmber(255, 214, 165, 91);
static const IColor kGreen(255, 127, 176, 105);
static const IColor kPen(255, 43, 90, 160);
static const IColor kTapeY(185, 222, 205, 140);
static const IColor kTapeB(170, 168, 196, 220);
static const IColor kKnobFace(255, 232, 223, 200);
static const IColor kTabOff(255, 220, 210, 186);
static const IColor kShadow(50, 60, 45, 30);
static const IColor kReceipt(255, 251, 248, 240);
static const IColor kWhite(255, 255, 255, 255);
static const IColor kStain(30, 139, 94, 52);
static const IColor kMuted(255, 100, 86, 69);
static const IColor kButtonFace(255, 251, 247, 234);
static const IColor kSelected(255, 249, 214, 174);
static const IColor kHover(255, 241, 225, 196);

class ScopedLanguage
{
public:
  explicit ScopedLanguage(const IEditorDelegate* delegate);
  ~ScopedLanguage() { SetLang(mPrevious); }
private:
  int mPrevious;
};

inline void DrawButtonSurface(IGraphics& g, const IRECT& r, bool selected, bool hover, bool disabled = false)
{
  g.FillRoundRect(disabled ? kCard : hover ? kHover : selected ? kSelected : kButtonFace, r, 4.f);
  g.DrawRoundRect(selected ? kCoral : kInkSoft, r, 4.f, nullptr, selected ? 1.25f : 0.8f);
}

inline void DrawChevron(IGraphics& g, float x, float y)
{
  g.DrawLine(kMuted, x - 3.f, y - 1.5f, x, y + 1.5f, nullptr, 1.f);
  g.DrawLine(kMuted, x, y + 1.5f, x + 3.f, y - 1.5f, nullptr, 1.f);
}

class SegmentedControl : public IControl
{
public:
  SegmentedControl(const IRECT& r, int param, const std::vector<const char*>& labels, std::function<void(int)> changed = {})
  : IControl(r, param), mLabels(labels), mChanged(std::move(changed)) {}

  void Draw(IGraphics& g) override
  {
    const IRECT r = GetRECT();
    DrawButtonSurface(g, r, false, false);
    const float w = r.W() / mLabels.size();
    for (int i = 0; i < static_cast<int>(mLabels.size()); ++i)
    {
      const IRECT segment(r.L + i * w, r.T, r.L + (i + 1) * w, r.B);
      const bool selected = GetParam()->Int() == i;
      if (selected || i == mHover) DrawButtonSurface(g, segment.GetPadded(-2.f), selected, !selected);
      const char* label = mLabels[i];
      const char* font = static_cast<unsigned char>(label[0]) >= 128 ? "SoSorryZh" : "PatrickHand";
      g.DrawText(IText(15, kInk, font), label, segment);
    }
  }
  void OnMouseDown(float x, float, const IMouseMod& mod) override
  {
    if (!mod.L) return;
    const int index = IndexAt(x);
    if (index == GetParam()->Int()) return;
    SetValueFromUserInput(GetParam()->ToNormalized(index));
    if (mChanged) mChanged(index);
  }
  void OnMouseOver(float x, float y, const IMouseMod& mod) override
  {
    const int hover = IndexAt(x);
    if (hover != mHover)
    {
      mHover = hover;
      SetDirty(false);
    }
    GetUI()->SetMouseCursor(ECursor::HAND);
    IControl::OnMouseOver(x, y, mod);
  }
  void OnMouseOut() override
  {
    mHover = -1;
    IControl::OnMouseOut();
  }

private:
  int IndexAt(float x) const
  {
    const int n = static_cast<int>(mLabels.size());
    return std::clamp(static_cast<int>((x - GetRECT().L) * n / GetRECT().W()), 0, n - 1);
  }
  std::vector<const char*> mLabels;
  std::function<void(int)> mChanged;
  int mHover = -1;
};

class LabeledToggleControl : public IControl
{
public:
  LabeledToggleControl(const IRECT& r, int param, const char* label, const char* off, const char* on)
  : IControl(r, param), mLabel(label), mOn(on), mOff(off) {}

  void Draw(IGraphics& g) override
  {
    const ScopedLanguage language(GetDelegate());
    const bool on = GetParam()->Bool();
    const IRECT r = GetRECT();
    DrawButtonSurface(g, r, on, mMouseIsOver);
    const char* value = on ? mOn : mOff;
    if (*mLabel)
    {
      g.DrawText(IText(13, kInk, FontFor("PatrickHand")), mLabel, r.GetReducedFromRight(25.f));
      g.DrawText(IText(12, kInk, FontFor("Roboto-Regular")), value, r.GetFromRight(26.f));
    }
    else
      g.DrawText(IText(14, kInk, FontFor("PatrickHand")), value, r);
  }
  void OnMouseDown(float, float, const IMouseMod& mod) override
  {
    if (mod.L) SetValueFromUserInput(GetParam()->Bool() ? 0.0 : 1.0);
  }
  void OnMouseOver(float x, float y, const IMouseMod& mod) override
  {
    GetUI()->SetMouseCursor(ECursor::HAND);
    IControl::OnMouseOver(x, y, mod);
  }

private:
  const char* mLabel;
  const char* mOn;
  const char* mOff;
};

inline double NowSec()
{
  using namespace std::chrono;
  return duration_cast<duration<double>>(steady_clock::now().time_since_epoch()).count();
}

inline const IColor& TypeColor(int t)
{
  static const IColor c[4] = {kBlue, kAmber, kCoral, kGreen};
  return c[t < 0 || t > 3 ? 0 : t];
}

// dashed line helper (IGraphics has no built-in dash)
inline void DashedLine(IGraphics& g, const IColor& c, float x1, float y1, float x2, float y2, float thickness = 1.f, float dash = 3.f)
{
  const float dx = x2 - x1, dy = y2 - y1;
  const float len = std::sqrt(dx * dx + dy * dy);
  if (len < 1.f) return;
  const float ux = dx / len, uy = dy / len;
  for (float p = 0; p < len; p += dash * 2.f)
  {
    const float e = std::min(p + dash, len);
    g.DrawLine(c, x1 + ux * p, y1 + uy * p, x1 + ux * e, y1 + uy * e, nullptr, thickness);
  }
}

inline void DashedRect(IGraphics& g, const IColor& c, const IRECT& r, float thickness = 1.f, float dash = 3.f)
{
  DashedLine(g, c, r.L, r.T, r.R, r.T, thickness, dash);
  DashedLine(g, c, r.R, r.T, r.R, r.B, thickness, dash);
  DashedLine(g, c, r.R, r.B, r.L, r.B, thickness, dash);
  DashedLine(g, c, r.L, r.B, r.L, r.T, thickness, dash);
}

// rotated tape strip; transform is restored afterwards
inline void Tape(IGraphics& g, float cx, float cy, float w, float h, float angle, const IColor& c)
{
  g.PathTransformTranslate(cx, cy);
  g.PathTransformRotate(angle);
  g.PathRect(IRECT(-w * 0.5f, -h * 0.5f, w * 0.5f, h * 0.5f));
  g.PathFill(c);
  g.PathTransformRotate(-angle);
  g.PathTransformTranslate(-cx, -cy);
}

inline void Card(IGraphics& g, const IRECT& r, const IColor& paper, const IColor& accent, bool fold = true)
{
  g.FillRoundRect(kShadow, r.GetTranslated(2.f, 3.f), 4.f);
  g.FillRoundRect(paper, r, 4.f);
  g.DrawRoundRect(kInkSoft, r, 4.f, nullptr, 0.75f);
  g.FillRoundRect(accent, IRECT(r.L + 3, r.T + 2, r.R - 3, r.T + 4), 1.f);
  if (fold)
  {
    const float x = r.R - 2.f, y = r.B - 2.f;
    g.FillTriangle(IColor(55, 141, 119, 92), x - 12.f, y, x, y - 12.f, x, y);
    g.DrawLine(IColor(140, 255, 255, 255), x - 12.f, y, x, y - 12.f);
  }
}

// Static paper decoration and module headings.
class CollageDecorControl : public IControl
{
public:
  explicit CollageDecorControl(const IRECT& bounds)
  : IControl(bounds)
  {
    SetIgnoreMouse(true);
  }

  void Draw(IGraphics& g) override
  {
    const ScopedLanguage language(GetDelegate());
    const IText title(19, kInk, FontFor("PatrickHand"), EAlign::Near, EVAlign::Middle);
    const IText metadataText(12, kMuted, FontFor("Roboto-Regular"));

    // ---- header: rubber stamp logo ----
    g.PathTransformTranslate(90.f, 40.f);
    g.PathTransformRotate(-3.f);
    g.PathRect(IRECT(-72.f, -27.f, 72.f, 27.f));
    g.PathStroke(IColor(230, 200, 69, 44), 3.f);
    g.PathRect(IRECT(-71.f, -26.f, 73.f, 28.f));
    g.PathStroke(IColor(70, 200, 69, 44), 1.f);
    g.DrawText(IText(36, kCoral, "PatrickHand", EAlign::Center, EVAlign::Middle), "SoSorry", IRECT(-72.f, -26.f, 72.f, 8.f));
    g.DrawLine(kCoral, -60.f, 10.f, 60.f, 10.f, nullptr, 1.5f);
    g.DrawText(IText(10, kCoral, FontFor("PatrickHand"), EAlign::Center, EVAlign::Middle), Tr(kStrTagline), IRECT(-72.f, 11.f, 72.f, 25.f));
    g.PathTransformRotate(3.f);
    g.PathTransformTranslate(-90.f, -40.f);

    // robot sticker tape
    Tape(g, 212.f, 10.f, 40.f, 12.f, -4.f, kTapeY);

    // ---- TRIGGER index card ----
    const IRECT trig(12, 92, 196, 368);
    Card(g, trig, IColor(255, 250, 244, 227), kInkSoft);
    for (float y = trig.T + 26.f; y < trig.B - 8.f; y += 18.f)
      g.DrawLine(IColor(90, 192, 173, 137), trig.L + 4.f, y, trig.R - 4.f, y, nullptr, 0.75f);
    Tape(g, 104.f, 92.f, 56.f, 14.f, 2.f, kTapeY);
    g.DrawText(title, Tr(kStrTrigger), IRECT(22, 96, 186, 116));
    DashedLine(g, kInkSoft, 22.f, 290.f, 186.f, 290.f, 1.f, 3.f);
    g.DrawText(IText(14, kInk, FontFor("PatrickHand"), EAlign::Near, EVAlign::Middle), Tr(kStrSeed), IRECT(22, 295, 57, 319));

    // ---- NOISE sticker ----
    const IRECT noise(214, 92, 350, 368);
    Card(g, noise, IColor(255, 237, 244, 247), kBlue);
    g.DrawArc(IColor(22, 62, 112, 140), 251.f, 315.f, 29.f, 40.f, 286.f, nullptr, 3.f);
    Tape(g, 328.f, 92.f, 34.f, 12.f, 6.f, kTapeB);
    g.DrawText(title, Tr(kStrNoise), IRECT(224, 96, 314, 112));

    // ---- CRACKLE sticker ----
    const IRECT crack(366, 92, 502, 368);
    Card(g, crack, IColor(255, 250, 237, 216), kAmber);
    g.DrawLine(IColor(45, 151, 111, 73), 370.f, 286.f, 497.f, 278.f, nullptr, 1.5f);
    g.DrawLine(IColor(120, 255, 255, 255), 370.f, 287.5f, 497.f, 279.5f);
    Tape(g, 386.f, 92.f, 34.f, 12.f, -5.f, kTapeY);
    g.DrawText(title, Tr(kStrCrackle), IRECT(376, 96, 466, 112));
    // little spark waveform doodle
    g.PathMoveTo(378.f, 352.f);
    const float pts[][2] = {{392, 352}, {395, 342}, {398, 352}, {426, 352}, {429, 346}, {432, 352}, {464, 352}, {467, 340}, {470, 352}, {498, 352}};
    for (auto& p : pts) g.PathLineTo(p[0], p[1]);
    g.PathStroke(kInk, 1.2f);

    // ---- SAMPLE polaroid ----
    const IRECT samp(518, 92, 654, 368);
    Card(g, samp, IColor(255, 250, 237, 229), kCoral, false);
    Tape(g, 586.f, 92.f, 44.f, 13.f, 3.f, kTapeY);
    g.DrawText(title, Tr(kStrSample), IRECT(528, 96, 618, 112));

    // ---- TONE sticker ----
    const IRECT tone(670, 92, 806, 368);
    Card(g, tone, IColor(255, 239, 243, 225), kGreen);
    Tape(g, 760.f, 92.f, 34.f, 12.f, 5.f, kTapeB);
    g.DrawText(title, Tr(kStrTone), IRECT(680, 96, 770, 112));
    // ---- OUTPUT strip ----
    const IRECT out(826, 92, 894, 368);
    Card(g, out, IColor(255, 234, 224, 204), kInkSoft);
    Tape(g, 854.f, 92.f, 40.f, 12.f, -3.f, kTapeB);
    g.DrawText(IText(17, kInk, FontFor("PatrickHand")), Tr(kStrOutput), IRECT(828, 96, 892, 112));
    DashedLine(g, kInkSoft, 832.f, 250.f, 890.f, 250.f, 1.f, 3.f);
    g.DrawText(IText(11, kMuted, FontFor("Roboto-Regular"), EAlign::Center, EVAlign::Middle), Tr(kStrTanh), IRECT(828, 284, 892, 294));

    // ---- receipt timeline paper ----
    const IRECT rc(12, 380, 894, 452);
    g.FillRect(kShadow, rc.GetTranslated(1.f, 2.f));
    g.PathMoveTo(rc.L, rc.T);
    g.PathLineTo(rc.R, rc.T);
    g.PathLineTo(rc.R, 444.f);
    for (float x = rc.R; x > rc.L; x -= 12.f)
    {
      g.PathLineTo(x - 6.f, 452.f);
      g.PathLineTo(std::max(x - 12.f, rc.L), 444.f);
    }
    g.PathClose();
    g.PathFill(kReceipt);
    g.DrawText(IText(18, kInk, FontFor("PatrickHand"), EAlign::Near, EVAlign::Middle), Tr(kStrTimeline), IRECT(24, 384, 220, 398));
    g.DrawText(metadataText, Tr(kStrLast8), IRECT(380, 384, 540, 398));
    g.DrawText(IText(11, kMuted, FontFor("Roboto-Regular"), EAlign::Near, EVAlign::Middle), Tr(kStrLegend), IRECT(24, 436, 360, 446));
    // footer
    g.DrawText(IText(11, kMuted, FontFor("PatrickHand"), EAlign::Near, EVAlign::Middle),
               Tr(kStrFooter),
               IRECT(18, 456, 710, 476));
  }

};

// A param-bound dirty rectangle repaints the paper beneath the stamp when
// the limiter turns off, including when a host or preset changes the value.
class SafeStampControl : public IControl
{
public:
  SafeStampControl(const IRECT& bounds, int limiterParam)
  : IControl(bounds, limiterParam) { SetIgnoreMouse(true); }

  void Draw(IGraphics& g) override
  {
    if (!GetParam()->Bool()) return;
    const ScopedLanguage language(GetDelegate());
    const auto r = GetRECT();
    g.PathTransformSave();
    g.PathTransformTranslate(r.MW(), r.MH());
    g.PathTransformRotate(-6.f);
    const IRECT stamp(-30.f, -9.f, 30.f, 9.f);
    g.PathRect(stamp);
    g.PathStroke(kCoral, 2.f);
    g.DrawText(IText(12, kCoral, FontFor("Roboto-Regular")), Tr(kStrSafe), stamp);
    g.PathTransformRestore();
  }
};

// ---------------------------------------------------------------------------
// Robot assistant sticker: blinks, eyes follow the mouse, opens mouth on
// events, sweats on sample playback, antenna LED lit while limiter is on.
class RobotControl : public IControl
{
public:
  RobotControl(const IRECT& bounds, int limiterParamIdx, std::function<void()> poke)
  : IControl(bounds), mLimiterIdx(limiterParamIdx), mPoke(std::move(poke))
  {
    SetTooltip(Tr(kStrRobotTip));
  }

  void OnMouseDown(float, float, const IMouseMod& mod) override
  {
    if (!mod.L) return;
    mPokeUntil = NowSec() + 0.65;
    SetDirty(false);
    if (mPoke) mPoke();
  }

  void OnMouseOver(float x, float y, const IMouseMod& mod) override
  {
    GetUI()->SetMouseCursor(ECursor::HAND);
    IControl::OnMouseOver(x, y, mod);
  }

  void OnEvent(int type)
  {
    mLastType = type;
    mMouthUntil = NowSec() + 0.5;
    SetDirty(false);
  }

  void Draw(IGraphics& g) override
  {
    const IRECT r = GetRECT();
    const float cx = r.MW(), cy = r.T + 40.f;
    const double now = NowSec();

    // antenna + LED
    g.DrawLine(kInk, cx, r.T + 14.f, cx, r.T + 6.f, nullptr, 2.5f);
    const bool aligned = GetDelegate() && GetDelegate()->GetParam(mLimiterIdx)->Bool();
    g.PathCircle(cx, r.T + 5.f, 3.5f);
    g.PathFill(aligned ? kCoral : kInkSoft);

    // head
    const IRECT head(r.L + 6, r.T + 14, r.R - 6, r.B - 4);
    g.FillRoundRect(IColor(65, 54, 64, 72), head.GetTranslated(2.f, 3.f), 10.f);
    g.FillRoundRect(IColor(255, 187, 218, 228), head, 10.f);
    g.DrawRoundRect(IColor(255, 48, 78, 91), head, 10.f, nullptr, 2.2f);
    g.DrawRoundRect(IColor(140, 255, 255, 255), head.GetPadded(-3.f), 8.f, nullptr, 1.f);

    // blink schedule
    if (now > mBlinkAt + 0.14) mBlinkAt = now + 2.6 + 1.8 * PseudoRand();
    const bool poked = now < mPokeUntil;
    const bool blinking = poked || (now < mBlinkAt + 0.14 && now > mBlinkAt);

    // eyes follow mouse
    float mx = cx, my = cy;
    if (GetUI()) GetUI()->GetMouseLocation(mx, my);
    const float dx = std::max(-2.5f, std::min(2.5f, (mx - cx) / 60.f));
    const float dy = std::max(-2.f, std::min(2.f, (my - cy) / 60.f));
    const float ey = cy - 6.f;
    for (float ex : {cx - 10.f, cx + 10.f})
    {
      if (blinking)
      {
        g.DrawLine(kInk, ex - 6.f, ey, ex + 6.f, ey, nullptr, 2.5f);
      }
      else
      {
        g.PathCircle(ex, ey, 7.f);
        g.PathFill(kWhite);
        g.PathCircle(ex, ey, 7.f);
        g.PathStroke(kInk, 1.5f);
        g.PathCircle(ex + dx, ey + dy, 2.6f);
        g.PathFill(kInk);
      }
    }

    // mouth
    const bool talking = now < mMouthUntil;
    const bool sorry = !poked && talking && mLastType == 2;
    if (sorry)
    {
      g.PathArc(cx, cy + 18.f, 7.f, -70.f, 70.f);
      g.PathStroke(kInk, 2.5f);
      // sweat drop
      g.PathCircle(cx + 22.f, cy - 12.f, 3.f);
      g.PathFill(kBlue);
      g.PathTriangle(cx + 22.f, cy - 19.f, cx + 19.5f, cy - 12.f, cx + 24.5f, cy - 12.f);
      g.PathFill(kBlue);
    }
    else if (talking || poked)
    {
      g.PathCircle(cx, cy + 12.f, 4.f);
      g.PathStroke(kInk, 2.5f);
    }
    else
    {
      g.PathArc(cx, cy + 6.f, 8.f, 110.f, 250.f);
      g.PathStroke(kInk, 2.5f);
    }
  }

private:
  double PseudoRand() { mSeed = mSeed * 6364136223846793005ULL + 1442695040888963407ULL; return ((mSeed >> 33) & 0xFFFF) / 65535.0; }
  int mLimiterIdx;
  std::function<void()> mPoke;
  int mLastType = 0;
  double mMouthUntil = 0;
  double mPokeUntil = 0;
  double mBlinkAt = NowSec() + 2.0;
  uint64_t mSeed = 0x5053524E44564F53ULL;
};

// ---------------------------------------------------------------------------
// Chat events have their own cadence so rapid DSP events leave complete lines visible.
class ChatControl : public IControl
{
public:
  ChatControl(const IRECT& bounds, int muteParamIdx)
  : IControl(bounds, muteParamIdx) { SetIgnoreMouse(true); }

  void OnEvent(int type)
  {
    const double now = NowSec();
    if (GetParam()->Bool() || now < mNextEventAt) return;
    static constexpr StrKey quotes[] = {kStrQNoise0, kStrQCrackle0, kStrQSample0, kStrQTone0};
    const int source = std::clamp(type, 0, 3);
    Show(PickQuote(quotes[source]), now);
  }

  void OnDice()
  {
    if (!GetParam()->Bool()) Show(PickQuote(kStrQDice0), NowSec());
  }

  void OnPoke()
  {
    const double now = NowSec();
    if (GetParam()->Bool() || now < mNextPokeAt) return;
    mNextPokeAt = now + 0.5;
    Show(PickQuote(kStrQPoke0), now);
  }

  void Draw(IGraphics& g) override
  {
    const ScopedLanguage language(GetDelegate());
    const IRECT r = GetRECT();
    const IColor tint(255, 216, 233, 238);
    const IColor outline(255, 68, 103, 114);
    const IRECT paper = r.GetPadded(-2.f);
    g.FillRoundRect(kShadow, paper.GetTranslated(1.f, 2.f), 6.f);
    g.FillRoundRect(tint, paper, 6.f);
    g.DrawRoundRect(outline, paper, 6.f, nullptr, 1.2f);
    g.DrawText(IText(14, outline, FontFor("PatrickHand"), EAlign::Near), Tr(kStrAssistantLog),
               IRECT(r.L + 12, r.T + 5, r.R - 12, r.T + 20));
    g.DrawText(IText(18, kInk, FontFor("PatrickHand"), EAlign::Near),
               Tr(GetParam()->Bool() ? kStrChatMuted : mCurrent),
               IRECT(r.L + 12, r.T + 21, r.R - 12, r.B - 4));
  }

private:
  StrKey PickQuote(StrKey first)
  {
    mSeed = mSeed * 6364136223846793005ULL + 1442695040888963407ULL;
    return static_cast<StrKey>(first + ((mSeed >> 32) & 3));
  }

  void Show(StrKey line, double now)
  {
    mCurrent = line;
    mNextEventAt = now + 3.0;
    SetDirty(false);
  }

  StrKey mCurrent = kStrChatStandby;
  double mNextEventAt = 0.0;
  double mNextPokeAt = 0.0;
  uint64_t mSeed = 0xA1B2C3D4E5F60718ULL;
};

// ---------------------------------------------------------------------------
// Token-style event timeline on the receipt. SYNC mode overlays beat grid.
class TimelineControl : public IControl
{
public:
  TimelineControl(const IRECT& bounds, int modeIdx, int gridIdx, std::function<double()> bpmFunc)
  : IControl(bounds), mModeIdx(modeIdx), mGridIdx(gridIdx), mBpmFunc(bpmFunc)
  {
    SetIgnoreMouse(true);
  }

  void PushEvent(int type)
  {
    mEvents.push_back({NowSec(), type});
    while (!mEvents.empty() && NowSec() - mEvents.front().t > 8.5) mEvents.erase(mEvents.begin());
    if (mEvents.size() > 256) mEvents.erase(mEvents.begin(), mEvents.begin() + 64);
    SetDirty(false);
  }

  void Draw(IGraphics& g) override
  {
    const ScopedLanguage language(GetDelegate());
    const IRECT r = GetRECT();
    const double now = NowSec();
    const IRECT lane(r.L, r.T + 19.f, r.R, r.B);
    const double pxPerSec = (lane.W() - 16.f) / 8.0;
    const int mode = GetDelegate() ? GetDelegate()->GetParam(mModeIdx)->Int() : 0;

    // beat grid in SYNC mode
    if (mode == 1 && mBpmFunc)
    {
      static const double kGridBeats[6] = {1.0, 0.5, 0.25, 0.125, 1.0 / 3.0, 1.0 / 6.0};
      const double bpm = mBpmFunc();
      const int gi = GetDelegate()->GetParam(mGridIdx)->Int();
      if (bpm > 1.0 && gi >= 0 && gi < 6)
      {
        const double spacing = 60.0 / bpm * kGridBeats[gi] * pxPerSec;
        if (spacing >= 5.0)
          for (double x = r.R; x > r.L; x -= spacing)
            g.DrawLine(IColor(60, 43, 38, 32), (float)x, lane.T, (float)x, lane.B, nullptr, 1.f);
      }
      char tag[48]; snprintf(tag, sizeof(tag), Tr(kStrSyncTag), bpm);
      g.DrawText(IText(12, kMuted, FontFor("Roboto-Regular"), EAlign::Far, EVAlign::Middle), tag, IRECT(r.R - 150, 384, r.R - 12, 398));
    }
    else
    {
      g.DrawText(IText(12, kMuted, FontFor("Roboto-Regular"), EAlign::Far, EVAlign::Middle),
                 mode == 2 ? Tr(kStrPoissonTag) : Tr(kStrFreeRun), IRECT(r.R - 150, 384, r.R - 12, 398));
    }

    // tokens: newest at the right edge, scrolling left
    for (const auto& e : mEvents)
    {
      const double age = now - e.t;
      if (age < 0 || age > 8.0) continue;
      const float x = (float)(r.R - 8.0 - age * pxPerSec);
      const IRECT b(x - 7, lane.MH() - 7, x + 7, lane.MH() + 7);
      g.PathRoundRect(b, 3.f);
      g.PathFill(TypeColor(e.type));
      const char letter[2] = {"NCST"[e.type < 0 || e.type > 3 ? 0 : e.type], 0};
      g.DrawText(IText(10, kInk, "Roboto-Regular", EAlign::Center, EVAlign::Middle, (float)((e.t * 7) - std::floor(e.t * 7)) * 6.f - 3.f), letter, b);
    }
    // now cursor
    g.DrawLine(kCoral, lane.R - 1, lane.T, lane.R - 1, lane.B, nullptr, 1.5f);
  }

private:
  struct Ev { double t; int type; };
  std::vector<Ev> mEvents;
  int mModeIdx, mGridIdx;
  std::function<double()> mBpmFunc;
};

// ---------------------------------------------------------------------------
// Draggable weight bar; shows the normalized share of the four event types,
// gated by the per-source enable switches (off = effective weight zero).
class WeightBarControl : public IControl
{
public:
  WeightBarControl(const IRECT& bounds, int paramIdx, int source,
                   const int weightIdx[4], const int onIdx[4], const IColor& fill)
  : IControl(bounds, paramIdx), mSource(source), mFill(fill)
  {
    for (int i = 0; i < 4; i++) { mWeights[i] = weightIdx[i]; mOns[i] = onIdx[i]; }
  }

  void Draw(IGraphics& g) override
  {
    const ScopedLanguage language(GetDelegate());
    const IRECT r = GetRECT();
    const IRECT bar(r.L, r.T, r.R, r.T + 6);
    double eff[4], sum = 0.0;
    for (int i = 0; i < 4; i++)
    {
      eff[i] = GetDelegate()->GetParam(mOns[i])->Bool() ? GetDelegate()->GetParam(mWeights[i])->Value() : 0.0;
      sum += std::max(eff[i], 0.0);
    }
    const float share = sum > 0 ? static_cast<float>(std::max(eff[mSource], 0.0) / sum) : 0.f;
    g.FillRect(kTabOff, bar);
    g.FillRect(mFill, IRECT(bar.L, bar.T, bar.L + bar.W() * share, bar.B));
    g.DrawRect(kInkSoft, bar, nullptr, 0.5f);
    char buf[32]; snprintf(buf, sizeof(buf), Tr(kStrWeightFmt), share * 100.f);
    g.DrawText(IText(11, kMuted, FontFor("Roboto-Regular"), EAlign::Near, EVAlign::Middle), buf, IRECT(r.L, r.T + 7, r.R, r.B));
  }

  void OnMouseDown(float x, float y, const IMouseMod& mod) override { Drag(x); }
  void OnMouseDrag(float x, float y, float dX, float dY, const IMouseMod& mod) override { Drag(x); }
  void OnMouseDblClick(float x, float y, const IMouseMod& mod) override
  {
    SetValueFromUserInput(GetParam()->GetDefault(true));
    GetUI()->SetAllControlsDirty();
  }

private:
  void Drag(float x)
  {
    const IRECT r = GetRECT();
    const double frac = std::max(0.0, std::min(1.0, static_cast<double>(x - r.L) / r.W()));
    SetValueFromUserInput(frac);
    GetUI()->SetAllControlsDirty();
  }
  int mSource;
  int mWeights[4], mOns[4];
  IColor mFill;
};

// ---------------------------------------------------------------------------
// 12-key semitone mask strip for the TONE scale. Click toggles a key and
// switches the preset to CUSTOM; a triangle marks the root.
class KeyStripControl : public IControl
{
public:
  KeyStripControl(const IRECT& bounds, int maskIdx, int presetIdx, int rootIdx)
  : IControl(bounds, maskIdx), mPresetIdx(presetIdx), mRootIdx(rootIdx) {}

  void Draw(IGraphics& g) override
  {
    const IRECT r = GetRECT();
    const int preset = GetDelegate()->GetParam(mPresetIdx)->Int();
    const int mask = preset == sosorry::kScaleCustom ? GetParam()->Int() : sosorry::ScalePresetMask(preset);
    const int root = GetDelegate()->GetParam(mRootIdx)->Int() % 12;
    const float kw = r.W() / 12.f;
    for (int i = 0; i < 12; i++)
    {
      const IRECT k(r.L + i * kw, r.T + 4.f, r.L + (i + 1) * kw - 1.f, r.B);
      g.FillRect((mask & (1 << i)) ? kCoral : kCard, k);
      g.DrawRect(kInkSoft, k, nullptr, 0.6f);
    }
    const float rx = r.L + root * kw + kw * 0.5f;
    g.PathTriangle(rx - 3.f, r.T, rx + 3.f, r.T, rx, r.T + 4.f);
    g.PathFill(kCoral);
  }

  void OnMouseDown(float x, float y, const IMouseMod& mod) override
  {
    const IRECT r = GetRECT();
    int i = static_cast<int>((x - r.L) / (r.W() / 12.f));
    i = std::max(0, std::min(11, i));
    const int preset = GetDelegate()->GetParam(mPresetIdx)->Int();
    const int currentMask = preset == sosorry::kScaleCustom ? GetParam()->Int() : sosorry::ScalePresetMask(preset);
    const int mask = currentMask ^ (1 << i);
    SetValueFromUserInput(GetParam()->ToNormalized(mask));
    GetDelegate()->SendParameterValueFromUI(mPresetIdx, 8.0 / 8.0); // CUSTOM
    SetDirty(false);
    GetUI()->SetAllControlsDirty();
  }
  void OnMouseOver(float x, float y, const IMouseMod& mod) override { GetUI()->SetMouseCursor(ECursor::HAND); IControl::OnMouseOver(x, y, mod); }

private:
  int mPresetIdx, mRootIdx;
};

// ---------------------------------------------------------------------------
// Compact octave range readout: click cycles the high octave, right-click
// the low one (keeps lo <= hi).
class OctRangeControl : public IControl
{
public:
  OctRangeControl(const IRECT& bounds, int loIdx, int hiIdx)
  : IControl(bounds, loIdx), mHiIdx(hiIdx) {}

  void Draw(IGraphics& g) override
  {
    const ScopedLanguage language(GetDelegate());
    char buf[24];
    snprintf(buf, sizeof(buf), Tr(kStrOctFmt), GetParam()->Int(), GetDelegate()->GetParam(mHiIdx)->Int());
    DrawButtonSurface(g, GetRECT(), false, mMouseIsOver);
    g.DrawText(IText(12, kInk, FontFor("Roboto-Regular"), EAlign::Center, EVAlign::Middle), buf, GetRECT());
  }

  void OnMouseDown(float x, float y, const IMouseMod& mod) override
  {
    int lo = GetParam()->Int(), hi = GetDelegate()->GetParam(mHiIdx)->Int();
    if (mod.R) lo = (lo <= 0) ? hi : lo - 1;
    else       hi = (hi >= 8) ? lo : hi + 1;
    SetValueFromUserInput(GetParam()->ToNormalized(lo));
    GetDelegate()->SendParameterValueFromUI(mHiIdx, hi / 8.0);
    SetDirty(false);
  }
  void OnMouseOver(float x, float y, const IMouseMod& mod) override { GetUI()->SetMouseCursor(ECursor::HAND); IControl::OnMouseOver(x, y, mod); }

private:
  int mHiIdx;
};

// ---------------------------------------------------------------------------
// Card gate: when a source is switched off, dim the whole card with a paper
// wash and swallow mouse input; when on, invisible and click-through.
class CardGateControl : public IControl
{
public:
  CardGateControl(const IRECT& bounds, int onIdx) : IControl(bounds, onIdx) {}

  void Draw(IGraphics& g) override
  {
    const bool on = GetParam()->Bool();
    SetIgnoreMouse(on);
    if (on) return;
    g.FillRect(IColor(120, 236, 227, 207), GetRECT());
    DashedRect(g, kInkSoft, GetRECT(), 1.f, 4.f);
  }
};

// ---------------------------------------------------------------------------
// Static label for the pulse-style frequency band.
class FreqLabelControl : public IControl
{
public:
  FreqLabelControl(const IRECT& bounds) : IControl(bounds) { SetIgnoreMouse(true); }
  void Draw(IGraphics& g) override
  {
    const ScopedLanguage language(GetDelegate());
    g.DrawText(IText(11, kInk, FontFor("Roboto-Regular"), EAlign::Center, EVAlign::Middle),
               Tr(kStrFreqLabel), GetRECT());
  }
};

// ---------------------------------------------------------------------------
// Small static text label (used for locked states).
class StaticLabelControl : public IControl
{
public:
  StaticLabelControl(const IRECT& bounds, const char* text) : IControl(bounds), mText(text) { SetIgnoreMouse(true); }
  void Draw(IGraphics& g) override
  {
    const ScopedLanguage language(GetDelegate());
    g.FillRect(kTabOff, GetRECT());
    g.DrawText(IText(11, kMuted, FontFor("Roboto-Regular"), EAlign::Center, EVAlign::Middle), mText.Get(), GetRECT());
  }
private:
  WDL_String mText;
};

// ---------------------------------------------------------------------------
// Sample waveform (polaroid photo area) + Tr(kStrSorry) flash on sample events.
class WaveformControl : public IControl
{
public:
  WaveformControl(const IRECT& bounds, std::function<const sosorry::SampleData*()> getter,
                  std::function<std::pair<double, double>()> regionGetter = nullptr,
                  std::function<void(double, double)> regionSetter = nullptr)
  : IControl(bounds), mGetter(getter), mRegionGetter(regionGetter), mRegionSetter(regionSetter) {}

  void OnEvent(int type)
  {
    if (type != 2) return;
    mSorryUntil = NowSec() + 0.9;
    if (!mShowSorry)
    {
      mShowSorry = true;
      SetDirty(false);
    }
  }

  void Tick()
  {
    if (mShowSorry && NowSec() >= mSorryUntil)
    {
      mShowSorry = false;
      SetDirty(false);
    }
  }

  void Draw(IGraphics& g) override
  {
    const ScopedLanguage language(GetDelegate());
    const IRECT r = GetRECT();
    g.FillRect(kInk, r);
    const sosorry::SampleData* s = mGetter ? mGetter() : nullptr;
    if (s != mCached) { mCached = s; ComputePeaks(s); }
    const float mid = r.MH();
    const int n = (int)mPeaks.size();
    if (n > 0)
    {
      for (int i = 0; i < n; i++)
      {
        const float x = r.L + 2.f + (r.W() - 4.f) * i / (n - 1);
        const float h = std::max(0.5f, mPeaks[i] * (r.H() * 0.45f));
        g.DrawLine(kPaper, x, mid - h, x, mid + h, nullptr, 1.f);
      }
    }
    // playback region: dim outside, coral handles at the bounds
    if (mRegionGetter && s && s->Valid())
    {
      const auto ab = mRegionGetter();
      const float xa = r.L + 2.f + (r.W() - 4.f) * (float)ab.first;
      const float xb = r.L + 2.f + (r.W() - 4.f) * (float)ab.second;
      g.FillRect(IColor(150, 43, 38, 32), IRECT(r.L, r.T, xa, r.B));
      g.FillRect(IColor(150, 43, 38, 32), IRECT(xb, r.T, r.R, r.B));
      for (float x : {xa, xb})
      {
        g.DrawLine(kCoral, x, r.T, x, r.B, nullptr, 1.5f);
        g.FillRect(kCoral, IRECT(x - 3.f, mid - 6.f, x + 3.f, mid + 6.f));
        g.DrawRect(kWhite, IRECT(x - 3.f, mid - 6.f, x + 3.f, mid + 6.f), nullptr, 0.8f);
      }
    }
    if (mShowSorry)
    {
      const IRECT b(r.R - 58, r.T + 3, r.R - 5, r.T + 23);
      g.FillRoundRect(IColor(255, 157, 55, 40), b, 5.f);
      g.DrawText(IText(13, kWhite, FontFor("PatrickHand")), Tr(kStrSorry), b);
    }
  }

  void OnMouseDown(float x, float y, const IMouseMod& mod) override
  {
    if (!mRegionGetter || !mRegionSetter) return;
    const IRECT r = GetRECT();
    const auto ab = mRegionGetter();
    const float xa = r.L + 2.f + (r.W() - 4.f) * (float)ab.first;
    const float xb = r.L + 2.f + (r.W() - 4.f) * (float)ab.second;
    mDragA = ab.first; mDragB = ab.second; mDragX = x;
    if (std::abs(x - xa) < 5.f) mDragMode = 1;
    else if (std::abs(x - xb) < 5.f) mDragMode = 2;
    else if (x > xa && x < xb) mDragMode = 3;
    else { mDragMode = 4; mDragA = mDragB = Frac(x); }
    GetUI()->SetMouseCursor(ECursor::SIZEWE);
  }

  void OnMouseDrag(float x, float y, float dX, float dY, const IMouseMod& mod) override
  {
    if (!mDragMode || !mRegionSetter) return;
    const double f = Frac(x);
    double a = mDragA, b = mDragB;
    if (mDragMode == 1) a = std::min(f, b - 0.01);
    else if (mDragMode == 2) b = std::max(f, a + 0.01);
    else if (mDragMode == 3)
    {
      const double span = mDragB - mDragA;
      const double d = f - Frac(mDragX);
      a = std::min(std::max(mDragA + d, 0.0), 1.0 - span);
      b = a + span;
    }
    else { a = std::min(mDragA, f); b = std::max(mDragA, f); if (b - a < 0.01) b = a + 0.01; }
    mRegionSetter(std::min(std::max(a, 0.0), 1.0), std::min(std::max(b, 0.0), 1.0));
    SetDirty(false);
  }

  void OnMouseUp(float x, float y, const IMouseMod& mod) override
  {
    if (mDragMode && mRegionSetter && mRegionGetter)
    {
      const auto ab = mRegionGetter();
      mRegionSetter(ab.first, ab.second); // final coalesced push
    }
    mDragMode = 0;
    if (GetUI()) GetUI()->SetMouseCursor(ECursor::ARROW);
    IControl::OnMouseUp(x, y, mod);
  }

private:
  double Frac(float x) const
  {
    const IRECT r = GetRECT();
    return std::min(std::max((double)(x - r.L - 2.f) / (r.W() - 4.f), 0.0), 1.0);
  }
  void ComputePeaks(const sosorry::SampleData* s)
  {
    mPeaks.clear();
    if (!s || !s->Valid()) return;
    const int bins = 132;
    mPeaks.resize(bins, 0.f);
    for (int c = 0; c < s->nChannels; c++)
      for (int i = 0; i < s->nFrames; i++)
      {
        const int b = (int)((int64_t)i * bins / s->nFrames);
        mPeaks[b] = std::max(mPeaks[b], std::abs(s->ch[c][i]));
      }
  }
  std::function<const sosorry::SampleData*()> mGetter;
  std::function<std::pair<double, double>()> mRegionGetter;
  std::function<void(double, double)> mRegionSetter;
  const sosorry::SampleData* mCached = nullptr;
  std::vector<float> mPeaks;
  double mSorryUntil = 0;
  bool mShowSorry = false;
  int mDragMode = 0;
  double mDragA = 0, mDragB = 1, mDragX = 0;
};

// ---------------------------------------------------------------------------
// Pool bar: cycle through pool entries, remove the current one.
// Layout: [prev] [i/n - name] [next] [x]
class PoolBarControl : public IControl
{
public:
  PoolBarControl(const IRECT& bounds, std::function<int()> size, std::function<int()> sel,
                 std::function<const char*(int)> name, std::function<void(int)> select,
                 std::function<void()> remove)
  : IControl(bounds), mSize(size), mSel(sel), mName(name), mSelect(select), mRemove(remove) {}

  void Draw(IGraphics& g) override
  {
    const ScopedLanguage language(GetDelegate());
    const IRECT r = GetRECT();
    g.FillRect(kTabOff, r);
    g.DrawRect(kInkSoft, r, nullptr, 0.6f);
    const int n = mSize ? mSize() : 0;
    const int i = mSel ? mSel() : 0;
    g.DrawText(IText(11, kInk, FontFor("Roboto-Regular"), EAlign::Center, EVAlign::Middle), "<", IRECT(r.L, r.T, r.L + 12, r.B));
    g.DrawText(IText(11, kInk, FontFor("Roboto-Regular"), EAlign::Center, EVAlign::Middle), ">", IRECT(r.R - 26, r.T, r.R - 14, r.B));
    g.DrawText(IText(11, kCoral, "Roboto-Regular", EAlign::Center, EVAlign::Middle), "x", IRECT(r.R - 14, r.T, r.R, r.B));
    const IRECT nameBounds(r.L + 14, r.T, r.R - 28, r.B);
    const IText nameText(11, kInk, FontFor("Roboto-Regular"));
    std::string label = Tr(kStrPoolEmpty);
    if (n > 0)
    {
      const std::string prefix = std::to_string(i + 1) + "/" + std::to_string(n) + " ";
      std::string name = mName ? mName(i) : "";
      label = prefix + name;
      IRECT measured = nameBounds;
      if (!name.empty() && g.MeasureText(nameText, label.c_str(), measured) > nameBounds.W())
      {
        do
        {
          size_t end = name.size() - 1;
          while (end > 0 && (static_cast<unsigned char>(name[end]) & 0xC0) == 0x80) --end;
          name.resize(end);
          label = prefix + name + "...";
          measured = nameBounds;
        }
        while (!name.empty() && g.MeasureText(nameText, label.c_str(), measured) > nameBounds.W());
      }
    }
    g.DrawText(nameText, label.c_str(), nameBounds);
  }

  void OnMouseDown(float x, float y, const IMouseMod& mod) override
  {
    const IRECT r = GetRECT();
    const int n = mSize ? mSize() : 0;
    if (n <= 0) return;
    const int i = mSel ? mSel() : 0;
    if (x < r.L + 12) mSelect((i + n - 1) % n);
    else if (x >= r.R - 14) { if (mRemove) mRemove(); }
    else if (x >= r.R - 26) mSelect((i + 1) % n);
    SetDirty(true);
  }
  void OnMouseOver(float x, float y, const IMouseMod& mod) override { GetUI()->SetMouseCursor(ECursor::HAND); IControl::OnMouseOver(x, y, mod); }

private:
  std::function<int()> mSize, mSel;
  std::function<const char*(int)> mName;
  std::function<void(int)> mSelect;
  std::function<void()> mRemove;
};

// ---------------------------------------------------------------------------
// Click-to-cycle enum selector (TYPE / SHAPE / GRID), typewriter look.
class CycleControl : public IControl
{
public:
  CycleControl(const IRECT& bounds, int paramIdx, const char* prefix, const std::vector<const char*>& options)
  : IControl(bounds, paramIdx), mPrefix(prefix), mOptions(options) {}

  void Draw(IGraphics& g) override
  {
    const ScopedLanguage language(GetDelegate());
    const IRECT r = GetRECT();
    const int v = GetParam()->Int();
    const char* opt = (v >= 0 && v < (int)mOptions.size()) ? mOptions[v] : "?";
    char buf[64]; snprintf(buf, sizeof(buf), "%s: %s", mPrefix.Get(), opt);
    DrawButtonSurface(g, r, false, mMouseIsOver);
    g.DrawText(IText(14, kInk, FontFor("PatrickHand")), buf, r.GetReducedFromRight(12.f));
    DrawChevron(g, r.R - 7.f, r.MH());
  }

  void OnMouseDown(float x, float y, const IMouseMod& mod) override
  {
    const int n = (int)mOptions.size();
    if (mod.R)
    {
      const int value = (GetParam()->Int() + n - 1) % n;
      SetValueFromUserInput(GetParam()->ToNormalized(value));
      GetUI()->SetAllControlsDirty();
      return;
    }

    IPopupMenu menu;
    for (int i = 0; i < n; ++i)
      menu.AddItem(mOptions[i], i, GetParam()->Int() == i ? IPopupMenu::Item::kChecked : IPopupMenu::Item::kNoFlags);
    GetUI()->CreatePopupMenu(*this, menu, GetRECT());
  }

  void OnPopupMenuSelection(IPopupMenu* menu, int) override
  {
    if (!menu || menu->GetChosenItemIdx() < 0) return;
    SetValueFromUserInput(GetParam()->ToNormalized(menu->GetChosenItemIdx()));
    GetUI()->SetAllControlsDirty();
  }
  void OnMouseOver(float x, float y, const IMouseMod& mod) override { GetUI()->SetMouseCursor(ECursor::HAND); IControl::OnMouseOver(x, y, mod); }

private:
  WDL_String mPrefix;
  std::vector<const char*> mOptions;
};

// ---------------------------------------------------------------------------
// Preset browser styled as a dashed paper tab.
class PresetControl : public IControl
{
public:
  PresetControl(const IRECT& bounds, std::vector<WDL_String> names, std::function<void(int)> restore)
  : IControl(bounds), mNames(std::move(names)), mRestore(restore) {}

  void SetCurrent(int index)
  {
    if (index >= 0 && index < (int)mNames.size() && index != mCur)
    {
      mCur = index;
      SetDirty(false);
    }
  }

  void Draw(IGraphics& g) override
  {
    const ScopedLanguage language(GetDelegate());
    const IRECT r = GetRECT();
    DrawButtonSurface(g, r, false, mMouseIsOver);
    g.DrawText(IText(17, kInk, FontFor("PatrickHand")), Tr(kStrPreset), IRECT(r.L, r.T + 2, r.R - 14, r.MH()));
    const char* name = (mCur >= 0 && mCur < (int)mNames.size()) ? mNames[mCur].Get() : "Init";
    g.DrawText(IText(13, kMuted, "Roboto-Regular"), name, IRECT(r.L, r.MH(), r.R - 14, r.B - 2));
    DrawChevron(g, r.R - 10.f, r.MH());
  }

  void OnMouseDown(float x, float y, const IMouseMod& mod) override
  {
    IPopupMenu menu;
    for (int i = 0; i < (int)mNames.size(); i++)
      menu.AddItem(mNames[i].Get(), i, i == mCur ? IPopupMenu::Item::kChecked : IPopupMenu::Item::kNoFlags);
    GetUI()->CreatePopupMenu(*this, menu, GetRECT());
  }

  void OnPopupMenuSelection(IPopupMenu* pMenu, int valIdx) override
  {
    if (!pMenu) return;
    const int idx = pMenu->GetChosenItemIdx();
    if (idx >= 0 && mRestore) { mRestore(idx); mCur = idx; SetDirty(false); }
  }

private:
  std::vector<WDL_String> mNames;
  std::function<void(int)> mRestore;
  int mCur = 0;
};

// ---------------------------------------------------------------------------
// Seed value readout (typewriter digits).
class SeedTextControl : public IControl
{
public:
  SeedTextControl(const IRECT& bounds, int paramIdx) : IControl(bounds, paramIdx) {}
  void Draw(IGraphics& g) override
  {
    char buf[32]; snprintf(buf, sizeof(buf), "%05d", GetParam()->Int());
    g.DrawText(IText(13, kInk, "Roboto-Regular", EAlign::Near, EVAlign::Middle), buf, GetRECT());
  }
};

// ---------------------------------------------------------------------------
// Factory library and local file import share the project's active sample pool.
enum class LibraryGroup { Voice, Impact, Effects };
struct LibraryItem { int id; LibraryGroup group; const char* name; };
inline constexpr LibraryItem kLibrarySamples[] = {
  {0, LibraryGroup::Voice, "builtin tag"},
#if defined(OS_WIN) && defined(SOSORRY_BUNDLE_MEME_SAMPLES)
#define SOSORRY_SAMPLE(id, group, name, path) {id, LibraryGroup::group, name},
#include "../resources/sample-library.inc"
#undef SOSORRY_SAMPLE
#endif
};

class SampleLibraryControl : public IControl
{
public:
  SampleLibraryControl(const IRECT& bounds, std::function<bool(int)> add)
  : IControl(bounds), mAdd(std::move(add)) { SetTooltip(Tr(kStrSampleLibraryTip)); }

  void Draw(IGraphics& g) override
  {
    const ScopedLanguage language(GetDelegate());
    const auto r = GetRECT();
    DrawButtonSurface(g, r, false, mMouseIsOver);
    g.DrawText(IText(13, kInk, FontFor("PatrickHand")), Tr(kStrSampleLibrary), r.GetReducedFromRight(11.f));
    DrawChevron(g, r.R - 7.f, r.MH());
  }

  void OnMouseDown(float, float, const IMouseMod& mod) override
  {
    if (!mod.L) return;
    const ScopedLanguage language(GetDelegate());
    IPopupMenu menu;
    struct Group { LibraryGroup id; StrKey title; };
    constexpr Group groups[] = {
      {LibraryGroup::Voice, kStrLibraryVoice}, {LibraryGroup::Impact, kStrLibraryImpact},
      {LibraryGroup::Effects, kStrLibraryEffects}
    };
    for (const auto& group : groups)
    {
      auto submenu = std::make_unique<IPopupMenu>();
      for (const auto& item : kLibrarySamples)
        if (item.group == group.id)
          submenu->AddItem(new IPopupMenu::Item(item.name, IPopupMenu::Item::kNoFlags, item.id));
      if (submenu->NItems()) menu.AddItem(Tr(group.title), submenu.release());
    }
    GetUI()->CreatePopupMenu(*this, menu, GetRECT());
  }

  void OnPopupMenuSelection(IPopupMenu* menu, int) override
  {
    const auto* item = menu ? menu->GetChosenItem() : nullptr;
    if (!item || !item->GetIsChoosable() || mAdd(item->GetTag())) return;
    const ScopedLanguage language(GetDelegate());
    GetUI()->ShowMessageBox(Tr(kStrLibraryAddFailed), Tr(kStrSampleLibrary), kMB_OK);
  }
  void OnMouseOver(float x, float y, const IMouseMod& mod) override
  {
    GetUI()->SetMouseCursor(ECursor::HAND);
    IControl::OnMouseOver(x, y, mod);
  }

private:
  std::function<bool(int)> mAdd;
};

class DropControl : public IControl
{
public:
  DropControl(const IRECT& bounds, std::function<bool(const char*)> load)
  : IControl(bounds), mLoad(std::move(load)) { SetTooltip(Tr(kStrImportSampleTip)); }

  void Draw(IGraphics& g) override
  {
    const ScopedLanguage language(GetDelegate());
    const auto r = GetRECT();
    DrawButtonSurface(g, r, false, mMouseIsOver);
    g.DrawText(IText(13, kPen, FontFor("PatrickHand")), Tr(kStrImportSample), r);
  }

  void OnDrop(const char* p) override
  {
    bool failed = false;
    while (p && *p)
    {
      const char* nl = strchr(p, '\n');
      WDL_String path;
      if (nl) { path.Set(p, static_cast<int>(nl - p)); p = nl + 1; }
      else { path.Set(p); p = nullptr; }
      if (path.GetLength() && !mLoad(path.Get())) failed = true;
    }
    if (failed) ReportFailure();
  }

  void OnMouseDown(float, float, const IMouseMod& mod) override
  {
    if (!mod.L || !GetUI()) return;
    WDL_String fileName, path;
    GetUI()->PromptForFile(fileName, path, EFileAction::Open, "wav aiff aifc",
      [this](const WDL_String& fn, const WDL_String&) {
        if (fn.GetLength() && !mLoad(fn.Get())) ReportFailure();
      });
  }
  void OnMouseOver(float x, float y, const IMouseMod& mod) override { GetUI()->SetMouseCursor(ECursor::HAND); IControl::OnMouseOver(x, y, mod); }

private:
  void ReportFailure()
  {
    const ScopedLanguage language(GetDelegate());
    GetUI()->ShowMessageBox(Tr(kStrImportFailed), Tr(kStrImportSample), kMB_OK);
  }

  std::function<bool(const char*)> mLoad;
};

// ---------------------------------------------------------------------------
// Compact dice action and its history buttons.
class DiceControl : public IControl
{
public:
  DiceControl(const IRECT& bounds, std::function<void()> roll) : IControl(bounds), mRoll(roll)
  {
    SetTooltip(Tr(kStrRollTip));
  }

  void Tick()
  {
    if (mSpinUntil <= 0.0) return;
    if (NowSec() >= mSpinUntil) mSpinUntil = 0.0;
    SetDirty(false);
  }

  void Draw(IGraphics& g) override
  {
    const ScopedLanguage language(GetDelegate());
    const IRECT r = GetRECT();
    DrawButtonSurface(g, r, true, mMouseIsOver);
    const float angle = mSpinUntil > 0.0 ? static_cast<float>(std::max(0.0, mSpinUntil - NowSec()) * 900.0) - 8.f : -8.f;
    const float cx = r.L + 14.f, cy = r.MH();
    g.PathTransformTranslate(cx, cy);
    g.PathTransformRotate(angle);
    g.FillRoundRect(kCoral, IRECT(-6.5f, -6.5f, 6.5f, 6.5f), 2.2f);
    const float pips[][2] = {{-3, -3}, {3, -3}, {0, 0}, {-3, 3}, {3, 3}};
    for (const auto& pip : pips)
    {
      g.PathCircle(pip[0], pip[1], 1.f);
      g.PathFill(kWhite);
    }
    g.PathTransformRotate(-angle);
    g.PathTransformTranslate(-cx, -cy);
    g.DrawText(IText(15, kInk, FontFor("PatrickHand")), Tr(kStrRoll), r.GetReducedFromLeft(24.f));
  }

  void OnMouseDown(float, float, const IMouseMod& mod) override
  {
    if (!mod.L) return;
    mSpinUntil = NowSec() + 0.4;
    SetDirty(false);
    mRoll();
  }
  void OnMouseOver(float x, float y, const IMouseMod& mod) override
  {
    GetUI()->SetMouseCursor(ECursor::HAND);
    IControl::OnMouseOver(x, y, mod);
  }

private:
  std::function<void()> mRoll;
  double mSpinUntil = 0.0;
};

class PaperButtonControl : public IControl
{
public:
  PaperButtonControl(const IRECT& bounds, const char* label, const char* tooltip, std::function<void()> action)
  : IControl(bounds), mLabel(label), mAction(std::move(action)) { SetTooltip(tooltip); }

  void Draw(IGraphics& g) override
  {
    const ScopedLanguage language(GetDelegate());
    DrawButtonSurface(g, GetRECT(), false, mMouseIsOver, IsDisabled());
    g.DrawText(IText(15, IsDisabled() ? kMuted : kInk, FontFor("PatrickHand")), mLabel, GetRECT());
  }
  void OnMouseDown(float, float, const IMouseMod& mod) override
  {
    if (mod.L && !IsDisabled()) mAction();
  }
  void OnMouseOver(float x, float y, const IMouseMod& mod) override
  {
    GetUI()->SetMouseCursor(ECursor::HAND);
    IControl::OnMouseOver(x, y, mod);
  }

private:
  const char* mLabel;
  std::function<void()> mAction;
};

#ifdef OS_WIN
inline constexpr float kMinZoom = 0.75f;
inline constexpr float kMaxZoom = 1.75f;

class ZoomCornerControl : public ICornerResizerControl
{
public:
  ZoomCornerControl(const IRECT& bounds, std::function<void(float)> changed)
  : ICornerResizerControl(bounds, 18.f, kInkSoft, kCoral, kCoral), mChanged(std::move(changed)) {}

  void OnMouseDown(float x, float y, const IMouseMod& mod) override
  {
    mInitialScale = GetUI()->GetDrawScale();
    mDragging = true;
    ICornerResizerControl::OnMouseDown(x, y, mod);
  }

  void OnRescale() override
  {
    ICornerResizerControl::OnRescale();
    if (!mDragging || GetUI()->GetResizingInProcess()) return;
    mDragging = false;
    const float scale = GetUI()->GetDrawScale();
    if (mChanged && mInitialScale != scale) mChanged(scale);
  }

  void OnMouseDblClick(float x, float y, const IMouseMod& mod) override
  {
    ICornerResizerControl::OnMouseDblClick(x, y, mod);
    if (mChanged) mChanged(GetUI()->GetDrawScale());
  }

private:
  float mInitialScale = 1.f;
  bool mDragging = false;
  std::function<void(float)> mChanged;
};

class ZoomControl : public IControl
{
public:
  ZoomControl(const IRECT& bounds, std::function<void(float)> changed)
  : IControl(bounds), mChanged(std::move(changed))
  {
    SetTooltip(Tr(kStrZoomTip));
  }

  void Draw(IGraphics& g) override
  {
    const IRECT r = GetRECT();
    DrawButtonSurface(g, r, false, mMouseIsOver);
    char label[24];
    snprintf(label, sizeof(label), "UI %ld%%", std::lround(g.GetDrawScale() * 100.f));
    g.DrawText(IText(13, kInk, "Roboto-Regular"), label, r.GetReducedFromRight(16.f));
    DrawChevron(g, r.R - 10.f, r.MH());
  }

  void OnMouseDown(float, float, const IMouseMod&) override
  {
    const long percent = std::lround(GetUI()->GetDrawScale() * 100.f);
    IPopupMenu menu;
    for (int i = 0; i < 5; ++i)
    {
      const int choice = 75 + i * 25;
      char label[12];
      snprintf(label, sizeof(label), "%d%%", choice);
      menu.AddItem(label, i, percent == choice ? IPopupMenu::Item::kChecked : IPopupMenu::Item::kNoFlags);
    }
    GetUI()->CreatePopupMenu(*this, menu, GetRECT());
  }

  void OnPopupMenuSelection(IPopupMenu* menu, int) override
  {
    if (!menu || menu->GetChosenItemIdx() < 0)
      return;
    auto* graphics = GetUI();
    const float zoom = kMinZoom + 0.25f * menu->GetChosenItemIdx();
    graphics->Resize(graphics->Width(), graphics->Height(), zoom);
    if (mChanged) mChanged(graphics->GetDrawScale());
  }

private:
  std::function<void(float)> mChanged;
};
#endif

} // namespace ssui

END_IGRAPHICS_NAMESPACE
END_IPLUG_NAMESPACE
