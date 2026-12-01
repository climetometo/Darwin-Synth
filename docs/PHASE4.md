# Phase 4 · 宿主参数与工程状态

VST3 和 Standalone 共用 30 个带稳定 ID 的参数。波形和滤波模式作为离散选项公开，连续参数沿用 DNA 的线性或对数尺度。宿主参数写入锁自由的独立参数，DSP 在分块入口读取当前值并沿用已有平滑。工厂音色及导入 DNA 使用完整快照交接，音频线程读取遇到正在变更的批次时沿用上一块的 Patch。

工程状态 v2 保存实时参数、上次选择的工厂音色、已生成的分支、每个节点的随机种子和繁殖设置、历史光标及收藏。旧 Phase 1 的 8 字节工厂音色状态可以迁移。无效、过大或截断的状态整块拒绝。载入工程会停止旧预览并丢弃旧工程的后台繁殖结果。

## 验证

Windows x64 Release 的 13 项 CTest 包含实际插件处理器的 MIDI 样本偏移、参数元数据、自动化后逐样本相同的状态回放、旧状态迁移以及完整历史二进制往返。pluginval 1.0.4 通过 8 级无界面验证，含参数模糊测试。

本机启动了 FL Studio 2024（24.2.2.4597），打开空白工程及 Plugin Manager。系统拒绝写入其默认 VST3 目录，宿主内扫描、MIDI 演奏、Automation Clip、保存重开和导出仍需在有临时安装权限的环境验证。[Image-Line 安装指南](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/basics_externalplugins.htm)

## 下一阶段

完成正式界面，显示实际波形与分支关系，并提供连接宿主参数的实时音色编辑控件。
