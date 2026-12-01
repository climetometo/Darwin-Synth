# 开发进度与恢复

工作基线为 `22ce947`。在 Windows x64 的 `main` 上逐阶段开发，每个已提交阶段对应 `docs/PHASE*.md` 的实际结果。发布产物和测试音频留在本地，仓库发布及项目许可等待维护者授权。

## 验证入口

用 Visual Studio 随附的 CMake 运行 `cmake --preset windows-x64`、`cmake --build --preset windows-release`、`ctest --preset windows-release -V`。本机已有 JUCE 缓存和 pluginval，均在忽略的 `build/` 内。

## 接续点

Phase 2–5 已完成 DNA 和进化核心、八候选互动、独立试听、收藏、JSON、宿主参数、版本化工程状态和正式窗口。离屏验收可在 Release 下运行 `DarwinHostTests editor out/phase5/darwin-synth.png`。Phase 6 从 DSP 切换平滑、长时与遗传压力测试、发布 README、手册、依赖与路径核查、可复现 Windows 归档继续。FL Studio 内的最终验收需要有写入系统 VST3 目录的权限。
