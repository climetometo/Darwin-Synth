# 依赖许可清单

| 依赖 | 版本与范围 | 许可依据 |
| --- | --- | --- |
| JUCE | `8.0.17-security`，音频、设备、窗口、VST3 适配与构建工具 | JUCE 模块使用 AGPL-3.0 或 JUCE 8 商业许可双授权。见[固定版本许可](https://github.com/juce-framework/JUCE/blob/8.0.17-security/LICENSE.md)。 |
| Steinberg VST 3 SDK | JUCE 内置的 VST 3 SDK 3.8.0，VST3 目标 | MIT。分发时保留原版权与许可文本。见[固定版本 SDK 许可](https://github.com/juce-framework/JUCE/blob/8.0.17-security/modules/juce_audio_processors_headless/format_types/VST3_SDK/LICENSE.txt)及[Steinberg 说明](https://steinbergmedia.github.io/vst3_dev_portal/pages/FAQ/Licensing.html)。 |
| zlib、libpng | JUCE 内嵌压缩和图像实现 | zlib 与 libpng 各自的许可。见上游 `modules/juce_core/zip/zlib/LICENSE` 与 `modules/juce_graphics/image_formats/pnglib/LICENSE`。 |
| IJG libjpeg | JUCE 内嵌 JPEG 实现 | Independent JPEG Group 的许可及声明。见上游 `modules/juce_graphics/image_formats/jpglib/README`。 |
| HarfBuzz、SheenBidi | JUCE 内嵌字体塑形与双向文本实现 | HarfBuzz 的 MIT 风格许可及 SheenBidi 的 Apache-2.0。见上游 `modules/juce_graphics/fonts/harfbuzz/COPYING` 与 `modules/juce_graphics/unicode/sheenbidi/LICENSE`。 |
| Visual Studio / MSVC、Windows SDK、CMake | 构建工具与 Windows 平台 API，未随仓库分发 | 分别遵循各工具及其再分发条款。 |

Phase 1 工厂音色参数、乐句与界面由工程生成。运行时无需采样、外部字体、商业插件代码或付费服务。Windows 目标使用系统音频后端。FLAC、Ogg Vorbis 和浏览器组件已关闭。

DARWIN 工程的发布许可待维护者确认。以 JUCE 开源授权发布组合产物时，需要遵守 AGPL-3.0 对应源码与许可义务。VST 3 SDK 的 MIT 许可保留其声明后可与该路径共用。发布前还需按实际构建开关复核内嵌组件完整清单、二进制许可声明、Windows 运行库分发方式，以及项目名称和素材。当前仓库保留这些上游许可说明，不指定项目自身许可证。

Windows Release 使用 MSVC 动态运行库。归档包含上表所列 JUCE 和内嵌组件的许可文本。MSVC 运行库由系统安装和更新，归档未捆绑运行库安装器。[Microsoft 分发说明](https://learn.microsoft.com/en-us/cpp/windows/redistributing-visual-cpp-files)

本地验收工具 pluginval v1.0.4 在项目之外独立执行。归档运行无需 pluginval。
