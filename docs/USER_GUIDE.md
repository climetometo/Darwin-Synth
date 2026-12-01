# Darwin Synth 使用手册

## 启动与安装

Windows x64 上可以直接运行 Standalone 的 `Darwin Synth.exe`。在音频设置中选择输出设备，连接 MIDI 键盘后选择对应输入。没有 MIDI 键盘时，可点 **Play live** 听当前音色演奏三秒乐句。

在 FL Studio 中，将完整的 `Darwin Synth.vst3` 目录复制到 Windows 默认 VST3 目录，例如 `%CommonProgramFiles%\VST3`。通过 **选项 → 管理插件** 启用验证并扫描。将 Darwin Synth 添加为乐器轨道，再输入 MIDI 或打开钢琴卷帘。默认目录可能要求 Windows 管理员权限。[Image-Line 插件安装指南](https://www.image-line.com/fl-studio-learning/fl-studio-online-manual/html/basics_externalplugins.htm)

如果 Windows 报告缺少 MSVC 运行库，安装微软提供的 x64 Visual C++ v14 Redistributable。[Microsoft 运行库下载说明](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist/)

## 进化一组音色

1. 打开界面后等初代渲染完成。也可输入最多 16 位十六进制的 **Seed**，点击 **New population**。
2. 用每张卡的 **Play** 试听相同乐句。每个预览独立渲染并匹配响度，试听不会替换键盘上正在演奏的音色。**Stop preview** 停止试听。
3. 勾选一个或多个 **Parent**。只选一个时会围绕其特征变异。选择多个时，振荡器、包络、滤波和效果各组会按亲缘组合继承。序号最小的已选父代是精英和锁定值来源。
4. **Strength** 调整变化幅度，**Rate** 调整变异概率。要保留某个参数，在参数下拉列表中选中该参数并打开 **Lock gene**。可反复切换列表以设置多把锁。
5. 点击 **Evolve**，让后台渲染和筛选下一代。如果设置使可用后代过少，可改选父代或取消部分锁。
6. 点击 **Use** 将候选载入当前 MIDI 音源，点击 **Save** 将候选复制到 **Saved Sounds**。

种子、父代选择、参数锁和突变设置共同决定这一轮的结果。固定软件版本和相同设置可以重现。点击右侧 **Lineage** 节点或用顶部世代菜单回到任意历史节点，再繁殖即可建立分支。

## 演奏、编辑与保存

**Factory presets** 载入内置原厂音色。**Live Instrument** 提供截止频率、共振、滤波包络、起音、释音、FM、合唱和输出控制。DAW 可自动化全部 30 个参数。编辑实时音色会保留历史候选和收藏中的原值。

**Import DNA** 加载 Darwin JSON 并载入 MIDI 音源。**Export DNA** 保存当前实时音色，包含现场旋钮调整和导出时的自动化值。共享单个音色使用 JSON。保存宿主工程可保留活动音色、历史、收藏和已生成节点的设置。阶段之间尚未生成的参数锁和父代选择由当前窗口管理。

每个工程最多 128 个历史节点和 128 个收藏。界面支持 1000 × 670 至 1500 × 980 像素，卡片中的波形来自实际试听信号并以单个候选的峰值缩放，便于辨识形状。

## 听音乐示例

发布包的 `Demos/Factory` 展示六款原厂音色，`Demos/Evolution` 包含固定种子的两代共 16 个音色及 DNA，可用其一致的乐句进行对比。
