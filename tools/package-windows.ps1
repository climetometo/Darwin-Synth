[CmdletBinding()]
param(
    [string]$BuildDir = 'build/windows-x64',
    [string]$OutputDir = 'out/release',
    [string]$JuceSource,
    [string]$JuceArchive
)

$ErrorActionPreference = 'Stop'
$repository = (Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
Push-Location -LiteralPath $repository
try {
    $changes = git status --porcelain
    if ($LASTEXITCODE -ne 0 -or $changes) { throw 'Commit the tested release tree before packaging.' }
    $revision = git rev-parse --short HEAD
    if ($LASTEXITCODE -ne 0) { throw 'Unable to read the release revision.' }
    $build = (Resolve-Path -LiteralPath $BuildDir).Path
    $cache = Join-Path $build 'CMakeCache.txt'
    $juceArchiveName = 'juce-8.0.17-security.zip'
    $juceArchiveHash = '2b41665e622bf84503002056c0315295eb0ba3be5075ce0791b09e5d86dd2aaa'
    if (!$JuceArchive) {
        $configuredArchive = (Select-String -LiteralPath $cache -Pattern '^DARWIN_JUCE_ARCHIVE:FILEPATH=').Line
        if ($configuredArchive) { $JuceArchive = $configuredArchive.Substring($configuredArchive.IndexOf('=') + 1) }
        if (!$JuceArchive) {
            $JuceArchive = @("third_party/$juceArchiveName", "build/deps/$juceArchiveName") |
                Where-Object { Test-Path -LiteralPath $_ -PathType Leaf } | Select-Object -First 1
        }
    }
    if (!$JuceArchive) { throw 'Supply the pinned JUCE source ZIP with -JuceArchive.' }
    $JuceArchive = (Resolve-Path -LiteralPath $JuceArchive).Path
    if ((Get-FileHash -LiteralPath $JuceArchive -Algorithm SHA256).Hash -ne $juceArchiveHash) {
        throw 'JUCE source ZIP SHA-256 does not match the CMake pin.'
    }

    if (!$JuceSource) {
        $line = (Select-String -LiteralPath $cache -Pattern '^DARWIN_JUCE_SOURCE_DIR:PATH=').Line
        if ($line) { $JuceSource = $line.Substring($line.IndexOf('=') + 1) }
        if (!$JuceSource) { $JuceSource = Join-Path $build '_deps/juce-src' }
    }

    $renderer = Join-Path $build 'DarwinRender_artefacts/Release/DarwinRender.exe'
    $standalone = Join-Path $build 'DarwinSynth_artefacts/Release/Standalone/Darwin Synth.exe'
    $vst = Join-Path $build 'DarwinSynth_artefacts/Release/VST3/Darwin Synth.vst3'
    $manifest = Get-Content -Raw -LiteralPath (Join-Path $vst 'Contents/Resources/moduleinfo.json')
    if ($manifest -notmatch '"Version":\s*"0\.9\.0"') { throw 'Expected Release VST3 version 0.9.0.' }
    if (!(Test-Path -LiteralPath $renderer -PathType Leaf) -or !(Test-Path -LiteralPath $standalone -PathType Leaf)) {
        throw 'Build the Release renderer, VST3 and Standalone before packaging.'
    }

    $release = 'Darwin-Synth-0.9.0-rc1'
    New-Item -ItemType Directory -Force -Path $OutputDir | Out-Null
    $output = (Resolve-Path -LiteralPath $OutputDir).Path
    $stage = Join-Path $output "$release-windows-x64"
    $binaryZip = "$stage.zip"
    $sourceZip = Join-Path $output "$release-source.zip"
    foreach ($path in @($stage, $binaryZip, $sourceZip)) {
        if (Test-Path -LiteralPath $path) { throw 'Release output already exists. Choose a new OutputDir.' }
    }

    New-Item -ItemType Directory -Path $stage | Out-Null
    Copy-Item -LiteralPath $vst -Destination $stage -Recurse
    Copy-Item -LiteralPath $standalone,$renderer,'LICENSE','README.md','CHANGELOG.md' -Destination $stage
    $documents = git ls-files -- docs
    if ($LASTEXITCODE -ne 0) { throw 'Unable to list tracked release documentation.' }
    foreach ($document in $documents) {
        $destination = Join-Path $stage $document
        New-Item -ItemType Directory -Force -Path (Split-Path -Parent $destination) | Out-Null
        Copy-Item -LiteralPath $document -Destination $destination
    }
    Set-Content -LiteralPath (Join-Path $stage 'BUILD-REVISION.txt') -Value $revision -Encoding ascii
    @(
        'Darwin Synth is licensed under the GNU Affero General Public License, version 3 only.'
        'See LICENSE and Third Party Notices for the full terms and upstream notices.'
        ''
        "Download $release-source.zip alongside this Windows archive from the same release:"
        'https://github.com/climetometo/Darwin-Synth/releases/tag/v0.9.0-rc1'
        'The source archive includes the project, build scripts, and the pinned JUCE source.'
    ) | Set-Content -LiteralPath (Join-Path $stage 'SOURCE-AND-LICENSE.txt') -Encoding ascii

    $presets = Join-Path $stage 'Factory DNA'
    $factoryDemos = Join-Path $stage 'Demos/Factory'
    $evolvedDemos = Join-Path $stage 'Demos/Evolution'
    & $renderer --factory-dna $presets
    if ($LASTEXITCODE -ne 0) { throw 'Factory preset export failed.' }
    & $renderer --self-test $factoryDemos
    if ($LASTEXITCODE -ne 0) { throw 'Factory WAV verification failed.' }
    & $renderer --population $evolvedDemos
    if ($LASTEXITCODE -ne 0) { throw 'Evolution demo verification failed.' }
    if (@(Get-ChildItem -LiteralPath $factoryDemos -Filter '*.wav').Count -ne 6 -or
        @(Get-ChildItem -LiteralPath $evolvedDemos -Filter '*.wav').Count -ne 16 -or
        @(Get-ChildItem -LiteralPath $presets -Filter '*.json').Count -ne 6 -or
        @(Get-ChildItem -LiteralPath $evolvedDemos -Filter '*.json').Count -ne 16) {
        throw 'Incomplete release render or preset count.'
    }

    $notices = Join-Path $stage 'Third Party Notices'
    New-Item -ItemType Directory -Path $notices | Out-Null
    $licenseFiles = [ordered]@{
        'JUCE.md' = 'LICENSE.md'
        'VST3-SDK.txt' = 'modules/juce_audio_processors_headless/format_types/VST3_SDK/LICENSE.txt'
        'zlib.txt' = 'modules/juce_core/zip/zlib/LICENSE'
        'libpng.txt' = 'modules/juce_graphics/image_formats/pnglib/LICENSE'
        'libjpeg.txt' = 'modules/juce_graphics/image_formats/jpglib/README'
        'HarfBuzz.txt' = 'modules/juce_graphics/fonts/harfbuzz/COPYING'
        'SheenBidi.txt' = 'modules/juce_graphics/unicode/sheenbidi/LICENSE'
    }
    foreach ($notice in $licenseFiles.GetEnumerator()) {
        Copy-Item -LiteralPath (Join-Path $JuceSource $notice.Value) -Destination (Join-Path $notices $notice.Key)
    }

    $files = Get-ChildItem -LiteralPath $stage -File -Recurse | Sort-Object FullName
    $files | ForEach-Object {
        $relative = $_.FullName.Substring($stage.Length + 1).Replace('\', '/')
        $hash = (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash.ToLowerInvariant()
        "$hash  $relative"
    } | Set-Content -LiteralPath (Join-Path $stage 'SHA256SUMS.txt') -Encoding ascii

    Add-Type -AssemblyName System.IO.Compression.FileSystem
    [IO.Compression.ZipFile]::CreateFromDirectory($stage, $binaryZip, [IO.Compression.CompressionLevel]::Optimal, $true)
    git -c core.autocrlf=false archive --format=zip --prefix=Darwin-Synth/ --output=$sourceZip HEAD
    if ($LASTEXITCODE -ne 0) { throw 'Source archive failed.' }
    $sourceArchive = [IO.Compression.ZipFile]::Open($sourceZip, [IO.Compression.ZipArchiveMode]::Update)
    try {
        [IO.Compression.ZipFileExtensions]::CreateEntryFromFile(
            $sourceArchive, $JuceArchive, "Darwin-Synth/third_party/$juceArchiveName",
            [IO.Compression.CompressionLevel]::NoCompression) | Out-Null
    } finally {
        $sourceArchive.Dispose()
    }
    $archives = Get-FileHash -LiteralPath $binaryZip,$sourceZip -Algorithm SHA256
    $archives | ForEach-Object { "$($_.Hash.ToLowerInvariant())  $([IO.Path]::GetFileName($_.Path))" } |
        Set-Content -LiteralPath (Join-Path $output 'ARCHIVE-SHA256.txt') -Encoding ascii
    $archives | Format-Table -AutoSize
} finally {
    Pop-Location
}
