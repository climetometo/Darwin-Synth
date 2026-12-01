# 开发进度与恢复

工作基线为 `22ce947`。在 Windows x64 的 `main` 上逐阶段开发，每个已提交阶段对应 `docs/PHASE*.md` 的实际结果。发布产物和测试音频留在本地，仓库发布及项目许可等待维护者授权。

## 验证入口

用 Visual Studio 随附的 CMake 运行 `cmake --preset windows-x64`、`cmake --build --preset windows-release`、`ctest --preset windows-release -V`。本机已有 JUCE 缓存和 pluginval，均在忽略的 `build/` 内。发布候选需重新运行所有测试、pluginval 和发布复核。

## 接续点

Phase 2/3 已实现 DNA、进化筛选、候选试听、历史分支、收藏、导入导出。Phase 4 已实现 30 个宿主参数、完整工程保存恢复与 Phase 1 状态迁移，13 项 CTest 和 pluginval 8 级通过。FL Studio 内验收所需的默认 VST3 目录需要管理员写入。接下来实现真实波形、可导航分支图、正式品牌界面与参数控件，然后做压力测试和本地发布归档。
