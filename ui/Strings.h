#pragma once
// SoSorry UI string table: EN / ZH. All user-visible text goes through Tr().
// Host-facing parameter names and preset names stay English by design.
// Included inside namespace ssui (see SoSorryUI.h).

enum StrKey
{
  // cards / strips
  kStrTrigger, kStrNoise, kStrCrackle, kStrSample, kStrTone, kStrOutput,
  // knobs
  kStrMin, kStrMax, kStrCooldown, kStrVoices, kStrCutMin, kStrCutMax,
  kStrLenMin, kStrLenMax, kStrGainMin, kStrGainMax, kStrPanSpread,
  kStrPitchRange, kStrReverse, kStrStart, kStrPlay, kStrMix, kStrGain,
  kStrDrive, kStrLimiter, kStrTanh,
  // cycle prefixes
  kStrType, kStrShape, kStrWave, kStrScale, kStrRoot,
  // toggle / tab values
  kStrOff, kStrOn, kStrSoft, kStrHard, kStrFull, kStrRnd,
  kStrFree, kStrSync, kStrPoisson,
  // enum options
  kStrWhite, kStrPink, kStrBrown, kStrRandom,
  kStrExp, kStrLin, kStrTri,
  kStrSine, kStrTriW, kStrSaw, kStrSqr, kStrPls, kStrRndW,
  kStrChrom, kStrMaj, kStrMinS, kStrPentP, kStrPentM, kStrBlues, kStrWhole, kStrHira, kStrCustom,
  // header / misc
  kStrPreset, kStrChat, kStrSeed, kStrSorry,
  kStrTimeline, kStrLast8, kStrLegend, kStrFooter,
  kStrWeightFmt, kStrOctFmt, kStrFreqLabel, kStrEdgeLocked, kStrFollow,
  kStrImportSample, kStrImportSampleTip, kStrSampleLibrary, kStrSampleLibraryTip, kStrPoolEmpty,
  kStrLibraryVoice, kStrLibraryImpact, kStrLibraryEffects, kStrLibraryAddFailed, kStrImportFailed,
  kStrChatStandby, kStrChatMuted,
  kStrLangZh, kStrLanguageTip, kStrZoomTip, kStrGrid, kStrProb, kStrDensity, kStrCluster,
  kStrSafe, kStrSyncTag, kStrFreeRun, kStrPoissonTag, kStrAssistantLog,
  kStrPulse, kStrEdge, kStrLck, kStrTagline, kStrSeedRoll, kStrSeedRollTip, kStrPlayTip,
  kStrRoll, kStrUndoLabel, kStrRedoLabel, kStrRollTip, kStrUndoTip, kStrRedoTip, kStrQDice0, kStrQDice1, kStrQDice2, kStrQDice3,
  // chat quotes: 4 per event type
  kStrQNoise0, kStrQNoise1, kStrQNoise2, kStrQNoise3,
  kStrQCrackle0, kStrQCrackle1, kStrQCrackle2, kStrQCrackle3,
  kStrQSample0, kStrQSample1, kStrQSample2, kStrQSample3,
  kStrQTone0, kStrQTone1, kStrQTone2, kStrQTone3,
  kStrQPoke0, kStrQPoke1, kStrQPoke2, kStrQPoke3, kStrRobotTip,
  kStrCount
};

inline int& LangRef() { static thread_local int lang = 0; return lang; }
inline int Lang() { return LangRef(); }
inline void SetLang(int l) { LangRef() = l ? 1 : 0; }

inline const char* Tr(StrKey k)
{
  static const char* en[kStrCount] = {
    "TRIGGER", "NOISE", "CRACKLE", "SAMPLE", "TONE", "OUTPUT",
    "MIN", "MAX", "COOLDOWN", "VOICES", "CUT MIN", "CUT MAX",
    "LEN MIN", "LEN MAX", "GAIN MIN", "GAIN MAX", "PAN SPREAD",
    "PITCH +/-", "REVERSE", "START", "PLAY", "MIX", "GAIN",
    "DRIVE", "LIMITER", "soft clip",
    "TYPE", "SHAPE", "WAVE", "SCALE", "ROOT",
    "OFF", "ON", "SOFT", "HARD", "FULL", "RND",
    "FREE", "SYNC", "POISSON",
    "WHITE", "PINK", "BROWN", "RANDOM",
    "EXP", "LIN", "TRI",
    "SINE", "TRI", "SAW", "SQR", "PLS", "RND",
    "CHROM", "MAJ", "MIN", "PENT+", "PENT-", "BLUES", "WHOLE", "HIRA", "CUSTOM",
    "PRESET", "CHAT", "SEED", "sorry!",
    "EVENT TIMELINE", "- last 8 s -", "N=noise  C=crackle  S=sample  T=tone",
    "* output may contain hallucinations. interruptions are not my intent.",
    "WEIGHT %.0f%%", "OCT %d-%d", "FREQ 500Hz-10kHz", "EDGE: HARD", "FOLLOW SCALE",
    "Import", "Click or drop WAV / AIFF here", "Library", "Add a built-in sample", "0/0 empty pool",
    "Voices", "Impacts", "Effects",
    "Could not add the sample. The pool holds up to 16 entries or 60 seconds.",
    "Some files could not be added. Use WAV or uncompressed AIFF, up to 10 seconds per file, 16 entries and 60 seconds total.",
    "standing by (ready to interrupt).", "(chat muted)",
    "中文", "Interface language", "Interface zoom", "GRID", "PROB", "DENSITY", "CLUSTER",
    "SAFE", "SYNC %.0f BPM", "FREE RUN", "POISSON", "ASSISTANT LOG >",
    "PULSE", "EDGE", "LCK", "RANDOM INTERRUPTER", "NEW", "Generate a new seed when unlocked", "Preview the selected sample",
    "Roll", "Undo", "Redo", "Randomize sound parameters", "Undo the last randomization", "Redo the last randomization",
    "temperature 2.0, top_p 1.0. i lost control.",
    "47 tokens sampled. none of them legal.",
    "sorry, not sorry. the dice decided.",
    "chaos mode engaged. limiter still on.",
    "hallucination detected. sorry.", "filling the silence for you.",
    "creative override in progress...", "this part needed more texture.",
    "added some vinyl dust. free.", "tiny explosion. my bad.",
    "crackle is a feature, right?", "seasoning your transients.",
    "sorry, i must repeat myself.", "training data overflow: purchase...",
    "this tag is for your own good.", "memorized this one perfectly.",
    "beep. yes, that was deliberate.", "pitch report: mostly behaving.",
    "a tiny pulse with big opinions.", "please excuse the frequency.",
    "ouch!", "hey! careful with the antenna.", "eep! i felt that.",
    "ow. still operational.", "Click the robot for a reaction"
  };
  static const char* zh[kStrCount] = {
    "触发", "噪声", "爆点", "采样", "音调", "输出",
    "最小", "最大", "冷却", "声部", "截止低", "截止高",
    "时长低", "时长高", "增益低", "增益高", "声像散布",
    "音高 +/-", "倒放", "起点", "试听", "混合", "增益",
    "驱动", "限幅", "软限幅",
    "类型", "形状", "波形", "音阶", "根音",
    "关", "开", "软", "硬", "整段", "随机",
    "自由", "同步", "泊松",
    "白", "粉", "棕", "随机",
    "指数", "线性", "三角",
    "正弦", "三角", "锯齿", "方波", "脉冲", "随机",
    "半音", "大调", "小调", "大五声", "小五声", "布鲁斯", "全音", "都节", "自定义",
    "预设", "聊天", "种子", "抱歉！",
    "事件时间线", "- 最近 8 秒 -", "N=噪声  C=爆点  S=采样  T=音调",
    "* 输出可能包含幻觉。打断并非我的本意。",
    "权重 %.0f%%", "八度 %d-%d", "频段 500Hz-10kHz", "硬包络", "跟随",
    "导入", "点击或拖入 WAV / AIFF", "内置库", "添加内置采样", "0/0 空池",
    "人声", "碰撞", "拟音",
    "无法添加采样。采样池最多容纳 16 条，合计不超过 60 秒。",
    "有文件未能导入。请使用 WAV 或无压缩 AIFF，单条最多 10 秒，最多 16 条，合计不超过 60 秒。",
    "待命中（随时准备打断）。", "（聊天已静音）",
    "中文", "界面语言", "界面缩放", "网格", "概率", "密度", "聚集",
    "安全", "同步 %.0f BPM", "自由运行", "泊松", "助手日志 >",
    "脉冲", "包络", "锁", "随机打断器", "更新", "解锁后生成新种子", "试听当前采样",
    "随机", "撤销", "重做", "随机调整声音参数", "撤销上次随机调整", "重做上次随机调整",
    "temperature 2.0、top_p 1.0。我失控了。",
    "采样出 47 个 token，没一个合法。",
    "抱歉，也不抱歉。骰子决定的。",
    "混乱模式启动。限幅还开着。",
    "检测到幻觉。抱歉。", "替你填补沉默。",
    "创意覆盖进行中……", "这部分需要更多质感。",
    "加了点黑胶灰尘。免费。", "小爆炸。我的错。",
    "爆点算是特性，对吧？", "给你的瞬态调调味。",
    "抱歉，我必须重复自己。", "训练数据溢出：purchase……",
    "这条标签是为你好。", "这条我背得滚瓜烂熟。",
    "哔。对，我是故意的。", "音高报告：基本听话。",
    "小脉冲，大脾气。", "抱歉，这个频率有点任性。",
    "哎哟！", "喂！小心我的天线。", "咿！我感觉到了。",
    "疼。还能运行。", "点一下机器人看看它的反应"
  };
  const int l = Lang();
  const char* s = (l ? zh : en)[k];
  return s ? s : "";
}

// font family for a text run: ZH uses the subsetted WenKai, EN keeps the collage fonts
inline const char* FontFor(const char* enFont)
{
  return Lang() ? "SoSorryZh" : enFont;
}
