# Monta em dist/ os ZIPs que as pessoas baixam. Rode depois de compilar em Release.
param([string]$BuildDir = "$PSScriptRoot/../build", [string]$JuceSource = '')
$ErrorActionPreference = 'Stop'
$root = Resolve-Path "$PSScriptRoot/.."
$build = Resolve-Path $BuildDir
$dist = "$root/dist"
$juce = if ($JuceSource) { Resolve-Path $JuceSource } else { "$build/_deps/juce-src" }
if (Test-Path $dist) { Remove-Item $dist -Recurse -Force }
New-Item $dist -ItemType Directory | Out-Null

# Licenças do que vai dentro do binário.
$licenses = "$build/licencas.txt"
$sources = [ordered]@{
  'JUCE'                  = "$juce/LICENSE.md"
  'VST3 SDK'              = "$juce/modules/juce_audio_processors_headless/format_types/VST3_SDK/LICENSE.txt"
  'zlib'                  = "$juce/modules/juce_core/zip/zlib/LICENSE"
  'libpng'                = "$juce/modules/juce_graphics/image_formats/pnglib/LICENSE"
  'Independent JPEG Group' = "$juce/modules/juce_graphics/image_formats/jpglib/README"
  'libwebp'               = "$juce/modules/juce_graphics/image_formats/libwebp/COPYING"
  'HarfBuzz'              = "$juce/modules/juce_graphics/fonts/harfbuzz/COPYING"
  'SheenBidi'             = "$juce/modules/juce_graphics/unicode/sheenbidi/LICENSE"
  'LunaSVG'               = "$juce/modules/juce_graphics/drawables/lunasvg/LICENSE"
  'PlutoVG'               = "$juce/modules/juce_graphics/drawables/lunasvg/plutovg/LICENSE"
  'FLAC'                  = "$juce/modules/juce_audio_formats/codecs/flac/Flac Licence.txt"
  'Ogg'                   = "$juce/modules/juce_audio_formats/codecs/ogg/COPYING"
  'Vorbis'                = "$juce/modules/juce_audio_formats/codecs/vorbis/COPYING"
  'Opus'                  = "$juce/modules/juce_audio_formats/codecs/opus/opus/COPYING"
  'opusfile'              = "$juce/modules/juce_audio_formats/codecs/opus/opusfile/COPYING"
  'libopusenc'            = "$juce/modules/juce_audio_formats/codecs/opus/libopusenc/COPYING"
  'Barlow'                = "$root/src/ui/fonts/Barlow-OFL.txt"
  'JetBrains Mono'        = "$root/src/ui/fonts/JetBrainsMono-OFL.txt"
}
$text = foreach ($name in $sources.Keys) {
  "==================== $name ====================", (Get-Content -LiteralPath $sources[$name] -Raw), ''
}
Set-Content -LiteralPath $licenses -Value $text -Encoding utf8

function New-Package([string]$Artifact, [string]$ZipName) {
  if (-not (Test-Path $Artifact)) { throw "Não encontrei $Artifact" }
  $stage = "$build/pacote/$ZipName"
  if (Test-Path $stage) { Remove-Item $stage -Recurse -Force }
  New-Item $stage -ItemType Directory | Out-Null
  Copy-Item $Artifact $stage -Recurse
  Copy-Item "$PSScriptRoot/LEIA-ME.txt" $stage
  Copy-Item "$root/LICENSE" "$stage/LICENSE.txt"
  Copy-Item $licenses "$stage/LICENCAS-DE-TERCEIROS.txt"
  Compress-Archive -Path "$stage/*" -DestinationPath "$dist/$ZipName.zip"
}

New-Package "$build/XMixing_artefacts/Release/VST3/XMixing.vst3" 'XMixing-VST3-Windows-x64'


Get-ChildItem $dist -Filter *.zip | Sort-Object Name | ForEach-Object {
  "$((Get-FileHash $_.FullName -Algorithm SHA256).Hash.ToLower())  $($_.Name)"
} | Set-Content "$dist/SHA256SUMS.txt" -Encoding ascii
Get-Content "$dist/SHA256SUMS.txt"
