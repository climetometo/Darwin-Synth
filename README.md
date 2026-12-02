# Darwin Synth

Darwin Synth 是一款 Windows x64 进化式复音合成器，提供 VST3 和 Standalone。用同一个 MIDI 乐句比较八个候选，选择父代并保留关键基因，然后继续繁殖，或从任何历史节点建立分支。喜欢的音色可以直接用于 MIDI 演奏、复制到收藏或以 DNA JSON 分享。

- 16 复音，双振荡器、FM、滤波包络、LFO、合唱、延迟与混响。
- 真实渲染的响度、频带分布和动态轮廓用于筛选。候选卡显示实际试听波形。
- 30 个宿主参数、可复现的进化种子、可锁基因及版本化工程状态。
- 六个原创工厂音色，离线 48 kHz / 24-bit WAV 渲染。运行无需联网。

## 开始

Standalone 运行后可点 **Play live**。在 VST3 宿主中把 Darwin Synth 添加为乐器、发送 MIDI，或从候选卡试听。[用户手册](docs/USER_GUIDE.md)

~~~powershell
cmake --preset windows-x64
cmake --build --preset windows-release
ctest --preset windows-release
~~~

Windows 构建需要 Visual Studio 2022 的 C++ 桌面工作负载、Windows SDK 和 CMake 3.22+。默认锁定 JUCE 版本并核验下载内容，也可通过 `DARWIN_JUCE_SOURCE_DIR` 离线构建。[构建与本地打包指南](docs/BUILD.md)

## 开发与发布

- [发布说明](docs/RELEASE_NOTES.md)与[验收记录](docs/PHASE6.md)
- [架构与实时约束](docs/ARCHITECTURE.md)
- [项目路线图](docs/ROADMAP.md)、[变更记录](CHANGELOG.md)与[恢复记录](docs/DEVELOPMENT.md)
- [依赖许可及分发状态](docs/THIRD_PARTY.md)

当前版本为本地发布候选 0.9.0-rc1。Darwin Synth 原创代码采用 GNU Affero General Public License 第 3 版（`AGPL-3.0-only`）。[许可证全文](LICENSE)
