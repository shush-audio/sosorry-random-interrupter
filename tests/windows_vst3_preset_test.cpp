#define NOMINMAX
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

#include "pluginterfaces/base/ibstream.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"

using namespace Steinberg;
using namespace Steinberg::Vst;

#define CHECK(expr) do { if (!(expr)) { std::fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; } } while (false)

class MemoryStream final : public IBStream
{
public:
  tresult PLUGIN_API queryInterface(const TUID iid, void** result) override
  {
    *result = nullptr;
    if (std::memcmp(iid, INLINE_UID_OF(IBStream), sizeof(TUID)) != 0 &&
        std::memcmp(iid, INLINE_UID_OF(FUnknown), sizeof(TUID)) != 0) return kNoInterface;
    *result = static_cast<IBStream*>(this);
    addRef();
    return kResultOk;
  }
  uint32 PLUGIN_API addRef() override { return ++refs; }
  uint32 PLUGIN_API release() override { return --refs; }
  tresult PLUGIN_API read(void* buffer, int32 count, int32* actual) override
  {
    if (count < 0) return kInvalidArgument;
    const auto n = std::min(static_cast<size_t>(count), data.size() - cursor);
    if (n) std::memcpy(buffer, data.data() + cursor, n);
    cursor += n;
    if (actual) *actual = static_cast<int32>(n);
    return kResultOk;
  }
  tresult PLUGIN_API write(void* buffer, int32 count, int32* actual) override
  {
    if (count < 0) return kInvalidArgument;
    const size_t end = cursor + count;
    if (end > data.size()) data.resize(end);
    if (count) std::memcpy(data.data() + cursor, buffer, count);
    cursor = end;
    if (actual) *actual = count;
    return kResultOk;
  }
  tresult PLUGIN_API seek(int64 offset, int32 mode, int64* pos) override
  {
    if (mode < kIBSeekSet || mode > kIBSeekEnd) return kInvalidArgument;
    if (mode == kIBSeekCur) offset += cursor;
    if (mode == kIBSeekEnd) offset += data.size();
    if (offset < 0 || static_cast<size_t>(offset) > data.size()) return kInvalidArgument;
    cursor = static_cast<size_t>(offset);
    if (pos) *pos = offset;
    return kResultOk;
  }
  tresult PLUGIN_API tell(int64* pos) override { *pos = cursor; return kResultOk; }

  template<class T> T At(size_t offset) const
  {
    T value{};
    if (offset + sizeof(T) <= data.size()) std::memcpy(&value, data.data() + offset, sizeof(T));
    return value;
  }

  std::vector<unsigned char> data;

private:
  size_t cursor = 0;
  uint32 refs = 1;
};

int wmain(int argc, wchar_t** argv)
{
  CHECK(argc == 2);
  HMODULE module = LoadLibraryW(argv[1]);
  CHECK(module);
  auto init = reinterpret_cast<bool (*)()>(GetProcAddress(module, "InitDll"));
  auto exit = reinterpret_cast<bool (*)()>(GetProcAddress(module, "ExitDll"));
  auto getFactory = reinterpret_cast<IPluginFactory* (PLUGIN_API*)()>(GetProcAddress(module, "GetPluginFactory"));
  CHECK(init && exit && getFactory && init());
  auto* factory = getFactory();
  PClassInfo info{};
  CHECK(factory && factory->getClassInfo(0, &info) == kResultOk);
  IComponent* component = nullptr;
  CHECK(factory->createInstance(info.cid, INLINE_UID_OF(IComponent), reinterpret_cast<void**>(&component)) == kResultOk);
  CHECK(component && component->initialize(nullptr) == kResultOk);
  IEditController* editor = nullptr;
  CHECK(component->queryInterface(INLINE_UID_OF(IEditController), reinterpret_cast<void**>(&editor)) == kResultOk);
  CHECK(editor);

  constexpr ParamID missing = static_cast<ParamID>(-1);
  ParamID program = missing, lang = missing, mute = missing, trigger = missing;
  ParamID grid = missing, noise = missing, reverse = missing, follow = missing, density = missing;
  int programSteps = 0;
  for (int32 i = 0; i < editor->getParameterCount(); ++i)
  {
    ParameterInfo param{};
    CHECK(editor->getParameterInfo(i, param) == kResultOk);
    auto is = [&](const char16_t* title) { return std::char_traits<char16_t>::compare(param.title, title, std::char_traits<char16_t>::length(title) + 1) == 0; };
    if (param.flags & ParameterInfo::kIsProgramChange) { program = param.id; programSteps = param.stepCount; }
    if (is(u"Language")) lang = param.id;
    if (is(u"Chat Mute")) mute = param.id;
    if (is(u"Mode")) trigger = param.id;
    if (is(u"Grid")) grid = param.id;
    if (is(u"Noise Type")) noise = param.id;
    if (is(u"Reverse Prob")) reverse = param.id;
    if (is(u"Tone Follow Scale")) follow = param.id;
    if (is(u"Density")) density = param.id;
  }
  CHECK(program != missing && lang != missing && mute != missing && trigger != missing && programSteps == 11);
  CHECK(editor->setParamNormalized(lang, 1.0) == kResultOk);
  CHECK(editor->setParamNormalized(mute, 1.0) == kResultOk);

  MemoryStream before;
  CHECK(component->getState(&before) == kResultOk && before.At<int32>(0) == 0x53535431);
  const auto params = before.At<uint32>(8);
  CHECK(lang < params && mute < params && trigger < params);
  CHECK(grid < params && noise < params && reverse < params && follow < params && density < params);
  const size_t poolOffset = 12 + params * sizeof(double);
  CHECK(before.At<int32>(poolOffset) == 0x5353504C && before.At<int32>(poolOffset + 8) == 1);

  // Make the default Tag an edited project entry by changing its stored trim.
  const auto nameSize = before.At<uint32>(poolOffset + 12);
  const auto startOffset = poolOffset + 16 + nameSize + 2 * sizeof(int32) + sizeof(double);
  const double trim = 0.15;
  CHECK(startOffset + sizeof(double) <= before.data.size());
  std::memcpy(before.data.data() + startOffset, &trim, sizeof(trim));
  CHECK(before.seek(0, IBStream::kIBSeekSet, nullptr) == kResultOk && component->setState(&before) == kResultOk);

  struct PresetCase { int index; double mode; ParamID detail; double value; };
  const PresetCase cases[] = {
    {2, 1.0, grid, 2.0}, {0, 0.0, reverse, 20.0},
    {7, 1.0, grid, 5.0}, {8, 0.0, noise, 2.0},
    {9, 0.0, reverse, 100.0}, {10, 2.0, follow, 1.0}, {11, 2.0, density, 14.0}
  };
  for (const auto& preset : cases)
  {
    CHECK(editor->setParamNormalized(program, static_cast<double>(preset.index) / programSteps) == kResultOk);
    MemoryStream after;
    CHECK(component->getState(&after) == kResultOk);
    CHECK(after.At<double>(12 + lang * sizeof(double)) == 1.0);
    CHECK(after.At<double>(12 + mute * sizeof(double)) == 1.0);
    CHECK(after.At<double>(12 + trigger * sizeof(double)) == preset.mode);
    CHECK(after.At<double>(12 + preset.detail * sizeof(double)) == preset.value);
    CHECK(after.data.size() == before.data.size());
    CHECK(std::equal(before.data.begin() + poolOffset, before.data.end(), after.data.begin() + poolOffset));
  }

  editor->release();
  CHECK(component->terminate() == kResultOk);
  component->release();
  factory->release();
  CHECK(exit() && FreeLibrary(module));
  std::puts("VST3 host factory programs preserve language, chat and edited sample pool");
  return 0;
}
