# Windows x64 构建指南

安装 Visual Studio 2022（使用「使用 C++ 的桌面开发」工作负载）和 Windows SDK。使用 CMake 3.22+。如果 `cmake` 或 `ctest` 在 PowerShell 中不可用，打开 Visual Studio 的 Developer PowerShell，或使用 Visual Studio 安装目录中 `Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin` 下的同名程序。

在仓库根目录运行以下命令。从对应源码 ZIP 解压时，CMake 自动采用 `third_party/juce-8.0.17-security.zip`，核验 SHA-256 后本地解压。从普通 Git 检出构建时，CMake 下载并核验同一固定版本。已有 ZIP 可通过 `-DDARWIN_JUCE_ARCHIVE:FILEPATH=路径` 显式指定。

```powershell
cmake --preset windows-x64
cmake --build --preset windows-release
ctest --preset windows-release --verbose
```

已有 JUCE `8.0.17-security` 源码时，可用以下参数进行离线配置。将路径替换为机器上解压后的 JUCE 源码根目录。

```powershell
cmake --preset windows-x64 -D 'DARWIN_JUCE_SOURCE_DIR=C:/path/to/JUCE-8.0.17-security'
```

| 交付物 | Release 路径 |
| --- | --- |
| Standalone | `build/windows-x64/DarwinSynth_artefacts/Release/Standalone/Darwin Synth.exe` |
| VST3 | `build/windows-x64/DarwinSynth_artefacts/Release/VST3/Darwin Synth.vst3` |
| 离线渲染器 | `build/windows-x64/DarwinRender_artefacts/Release/DarwinRender.exe` |

```powershell
$renderer = './build/windows-x64/DarwinRender_artefacts/Release/DarwinRender.exe'
& $renderer --list
& $renderer --all out/phase1-audio
& $renderer 04-orbit-bells out/phase1-audio
```

同名 WAV 会由新一次渲染替换。Standalone 可以使用系统音频输出。宿主验证时，把整个 `.vst3` 包放入宿主扫描的 VST3 目录，再从宿主向乐器轨发送 MIDI。默认构建只在 `build` 下生成插件。

只运行纯 C++ DSP 测试时，可关闭 JUCE 目标。

```powershell
cmake -S . -B build/core -G 'Visual Studio 17 2022' -A x64 -DDARWIN_BUILD_AUDIO_APPS=OFF
cmake --build build/core --config Release
ctest --test-dir build/core -C Release --output-on-failure
```

## 本地发布候选

提交已验证的源码后，从仓库根目录运行以下脚本。输出包含源码 ZIP、Windows x64 ZIP 及展开的二进制目录。构建目录默认读取 `build/windows-x64`，可用 `-BuildDir` 指定其他已验证的 Release 构建。

~~~powershell
.\tools\package-windows.ps1
~~~

脚本生成并检查六个工厂 DNA、六个工厂 WAV 与 16 个进化 WAV 和对应 DNA。Windows 包含项目许可和第三方声明，对应源码 ZIP 保留固定版本的 JUCE 源码 ZIP。若脚本找不到缓存的 JUCE ZIP，请通过 `-JuceArchive` 提供，脚本会核验 SHA-256。

在同一个 GitHub Release 中上传 Windows ZIP、对应源码 ZIP 和 `ARCHIVE-SHA256.txt`。用新的 `-OutputDir` 可保留以往的归档。
