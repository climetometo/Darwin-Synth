# 开发进度与恢复

工作基线为 `22ce947`。当前在 Windows x64 的 `main` 上按阶段开发。每个已提交阶段对应 `docs/PHASE*.md` 的实际结果。所有发布产物和测试音频留在本地，仓库发布及项目许可等待维护者授权。

## 验证入口

用 Visual Studio 随附的 CMake 运行 `cmake --preset windows-x64`、`cmake --build --preset windows-release`、`ctest --preset windows-release -V`。本机已有 JUCE 缓存和 pluginval，路径均在忽略的 `build/` 内。发行候选最终需重新运行所有测试、pluginval 和发布复核。

## 接续点

Phase 2 已实现 Genome、三秒统一试听渲染、音频筛选、初始化和繁殖。Phase 3 从 `Source/Core/Genome.h` 的种群接口接入分支历史和收藏。使用独立试听路径，用户可明确将候选或收藏载入实时 MIDI 音源。随后按路线图完成状态与自动化、正式 GUI、性能与发布包。
