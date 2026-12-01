# Darwin Synth

Darwin Synth 是一个面向音乐制作的复音软件合成器。项目计划让用户通过试听、选择、交叉和变异来进化音色。Phase 1 提供合成引擎、离线 WAV 渲染器、工厂音色和 Windows x64 的 Standalone / VST3 初版。

## 试听

运行 Standalone，选择工厂音色，然后发送 MIDI 或点击 **Audition chord** 播放 C 大调和弦。再次点击可松开和弦。也可以用 `DarwinRender --all out/phase1-audio` 离线生成六个音乐片段。WAV 为 48 kHz、24-bit PCM、双声道。音色和乐句均由工程生成，无需采样素材或联网服务。

| 音色 | 听感 |
| --- | --- |
| Acid Bass | 带次低音和高共振滤波扫频的低音序列 |
| Drift Pad | 双锯齿失谐、慢起音和立体声合唱铺底 |
| Glass Keys | 三角波和方波叠加的分解和弦 |
| Orbit Bells | 非整数比例 FM、交叉延迟与混响 |
| Pulse Lead | 窄脉冲、带通和颤音主奏 |
| Ion Air | 噪声、三角波及高通调制纹理 |

## 开发

Windows x64 需要 Visual Studio 2022 的 C++ 桌面开发组件、Windows SDK 及 CMake 3.22 或更新版本。首次配置可自动获取固定版本 JUCE。已有本地 JUCE 源码时可全程离线构建。详细命令见[构建指南](docs/BUILD.md)。

```powershell
cmake --preset windows-x64
cmake --build --preset windows-release
ctest --preset windows-release
```

- [Phase 1 验证记录](docs/PHASE1.md)
- [架构与实时约束](docs/ARCHITECTURE.md)
- [项目路线图](docs/ROADMAP.md)
- [变更记录](CHANGELOG.md)
- [依赖许可与发布状态](docs/THIRD_PARTY.md)

项目自身的发布许可证待确认。
