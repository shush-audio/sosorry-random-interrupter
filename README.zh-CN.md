# SoSorry

**又一个 AI 写的音频插件。**

[English](README.md) · [试听 15 秒](docs/sosorry-preview.mp3?raw=true) · [下载 Windows x64 版](https://github.com/shush-audio/sosorry-random-interrupter/releases)

混音总觉得少了点什么。原来是副歌唱到一半，突然有人提醒你购买伴奏。

SoSorry 会往音轨里塞进噪声、黑胶爆点、几颗跑来串门的音符，还有你自己的采样。你决定它什么时候插嘴、能用哪些声音，机器人负责道歉。嫌它话多，可以把道歉关掉。

![SoSorry 中文界面，包含机器人、四种声源和事件时间线](docs/sosorry-windows-zh.png)

## 听听它干了什么

[▶ 同一段节拍，连放三遍 · MP3，15 秒](docs/sosorry-preview.mp3?raw=true)

| 时间 | 听点 |
| --- | --- |
| 0:00 | 96 BPM 的两小节原声。机器人暂时还没帮忙。 |
| 0:05 | **Pocket Signals** 加入有音高的短脉冲，左右声道里还夹着细碎的爆点。 |
| 0:10 | **Many Small Apologies** 让四种声源一起上场。留意被切碎的那句人声。 |

三段用的是同一个循环。后两段由 Windows 版 VST3 实际渲染，试听时已把三段响度调到接近。

## 第一次打开，可以这样玩

1. 在音轨上插入 **SoSorry** 的 VST3 或 CLAP 版本，也可以直接打开独立版。先调低监听音量，输入静音时它也会自己出声。
2. 想让它踩着拍子插嘴就选「同步」，想让它隔一阵来一下就选「自由」。选「泊松」会时疏时密，底部时间线会记下最近 8 秒的动静。
3. 到「采样 → 内置库」加一条声音，或把 WAV、AIFF 拖到「导入」上。拖动波形两端裁切，点「试听」，再切换到 **Reverse Cameo** 试试倒放。切换预设会保留你的采样池。
4. 点骰子随机一组声音参数，撤销和重做最多能回看 32 次随机操作。如果需要找人负责，可以点一下机器人。

发行包带有 12 个预设、8 条梗音效和原有的人声标签。公开源码版保留人声标签和文件导入功能。在右下角可以切换语言和缩放比例，Windows 会记住这两项设置。

## 安装

下载 **setup.exe** 可以一次选装独立版、VST3 和 CLAP。只需要其中一种时，也可以下载对应的 ZIP。手动安装 VST3 时请保留完整的插件文件夹。Windows x64 发行文件**尚未数字签名**，安装器需要管理员权限。装过旧版用户级安装包的话，请先卸载旧版，避免宿主扫描到两份插件。

[安装路径与参数说明（英文）](docs/guide.md) · [源码构建（英文）](docs/development.md) · [反馈问题](https://github.com/shush-audio/sosorry-random-interrupter/issues)

开发者 Skey · Shush Audio · [MIT 许可证](LICENSE) · [第三方声明与采样来源](resources/THIRD-PARTY-NOTICES.txt)
