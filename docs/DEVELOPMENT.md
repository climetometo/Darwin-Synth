# 开发进度与恢复

基线为 `22ce947`。本地 `main` 的提交逐一保存 Phase 2 DNA、Phase 3 进化流程、Phase 4 宿主、Phase 5 界面和 Phase 6 本地发布候选。工程与产物位置见各阶段验收记录。Windows x64 发布候选版本为 0.9.0-rc1。

## 复现

1. 使用 Visual Studio 随附的 CMake 运行 `cmake --preset windows-x64`、`cmake --build --preset windows-release`、`ctest --preset windows-release -V`。
2. 用保存于本机忽略目录的 pluginval 对 Release VST3 运行 10 级无界面验证。
3. 运行 `DarwinHostTests editor out/phase5/darwin-synth.png` 可重新绘制界面验收图。
4. 从已提交的工作树运行 `tools/package-windows.ps1`，输出位于 `out/release/`。另选 `-OutputDir` 可重复归档。

## 继续验收

先在可写入默认 VST3 目录的 Windows 测试环境放置完整已验证的包，打开 FL Studio 24.2.2 或更新版本。新建临时工程，扫描并加载 Darwin Synth，输入一段 MIDI，分别自动化 cutoff 和 gain，选中候选生成新世代并收藏，再保存、重开和导出 WAV。核对音色、收藏与历史恢复，保持测试工程和音频材质本地。将可复现结果追加进 [宿主验收记录](PHASE4.md) 和 [最终验收记录](PHASE6.md)。

项目已采用 AGPLv3。公开发布由维护者发起。对应源码与 Windows ZIP 同时提供，两个 ZIP 均排除 Git 历史、开发机缓存和测试日志。
