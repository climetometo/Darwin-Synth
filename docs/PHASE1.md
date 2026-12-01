# Phase 1 验证记录

## 环境

Windows 11 x64（10.0.26200）、Visual Studio 2022 Community、MSVC 19.44.35217、Windows SDK 10.0.26100.0、CMake 3.31.6、Git 2.55.0。处理器为 Intel Core i7-14650HX。使用已校验 SHA-256 的 JUCE `8.0.17-security` 源码离线构建。检测到 FL Studio 2024（24.2.2.4597）。

## 验收

Windows x64 Release 实际构建了 `DarwinRender.exe`、`Darwin Synth.exe` 和 `Darwin Synth.vst3`。Standalone 启动进入消息循环并正常退出。VST3 通过 [pluginval v1.0.4](https://github.com/Tracktion/pluginval/releases/tag/v1.0.4) 的 5 级无界面验证。Release CTest 5 项全部通过，总耗时 0.96 秒。

| 测试 | 覆盖内容 |
| --- | --- |
| `darwin.signal` | 标准 A4、两半音弯音、力度、六种波形、锯齿折叠谐波、工厂音色和合唱立体声。 |
| `darwin.midi` | 初始静音、无效 MIDI、同音重复击键、通道隔离、延音踏板、声部抢占和释放。 |
| `darwin.stability` | 参数钳位、NaN 和无穷值、随机种子、跨分块复现，以及在 8 / 44.1 / 48 / 96 / 192 kHz 和 1 / 16 / 63 / 127 / 512 / 1024 样本分块下的极端参数。 |
| `darwin.realtime` | 16 声部、48 kHz、128 样本块、1,600 个测量块。记录耗时和运算期间常规 C++ 堆分配数。 |
| `darwin.wav` | 六个乐句的 24-bit PCM WAV 写出、回读、格式、逐样本量化误差和音量检查。 |

16 声部测试的单块耗时中位数为 0.0598 ms，P95 为 0.0622 ms，最大值为 0.1680 ms。该设置的单块时间预算为 2.667 ms，测试期间常规 C++ 堆分配为 0 次。48 kHz 时，7,040 Hz 锯齿的第四次谐波折叠分量测得 −35.38 dBc。

## 试听输出

WAV 保存在本地 `out/phase1-audio/`。发布库跟踪生成音色和乐句的源代码，试听文件可重新渲染。

| WAV | 时长 | 峰值 dBFS | 门限 RMS dBFS |
| --- | ---: | ---: | ---: |
| `01-acid-bass.wav` | 7.26 秒 | −10.76 | −20.00 |
| `02-drift-pad.wav` | 9.96 秒 | −5.89 | −20.05 |
| `03-glass-keys.wav` | 8.45 秒 | −3.15 | −20.06 |
| `04-orbit-bells.wav` | 9.00 秒 | −7.69 | −20.06 |
| `05-pulse-lead.wav` | 8.40 秒 | −7.41 | −20.00 |
| `06-ion-air.wav` | 9.80 秒 | −3.64 | −20.05 |

## 当前限制

- Standalone 和 VST3 使用工厂音色选择与和弦试听界面，基础宿主状态只保存工厂音色序号。VST3 自动化、完整工程状态、FL Studio 扫描和实际播放在 Phase 4 验收。
- 离散波形和滤波模式立即切换，播放中切换工厂音色可能产生瞬态。FM 和饱和使用基础实现，强调制与高频仍可能产生折叠分量。
- 示例 WAV 使用不同乐句演示音色。其响度调整采用带门限的 RMS、峰值上限及最大增益约束。交互进化的统一试听乐句和响度匹配在 Phase 3 实现。

## 下一阶段

将 `Patch` 映射为带版本的 `Genome`，实现参数先验、归一化与耦合约束。加入可复现的种群初始化、交叉、变异、精英保留和锁定。用固定种子、JSON 往返及极端基因测试验收。
