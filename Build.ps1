param([ValidateSet('Debug','Release')][string]$Configuration='Release',[string]$JuceSource='')
$ErrorActionPreference='Stop'
if(Get-Process -Name 'Ableton Live*' -ErrorAction SilentlyContinue){throw 'Feche o Ableton Live antes de compilar (a compilacao usa muita memoria).'}
$cmd=Get-Command cmake -ErrorAction SilentlyContinue
$cmake=if($cmd){$cmd.Source}else{& "${env:ProgramFiles(x86)}\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products '*' -requires Microsoft.VisualStudio.Component.VC.CMake.Project -find 'Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe' | Select-Object -First 1}
if(-not $cmake){throw 'CMake / Visual Studio Build Tools nao encontrado'}
$a=@('-S',$PSScriptRoot,'-B',"$PSScriptRoot/build",'-A','x64')
if($JuceSource){$a+="-DFETCHCONTENT_SOURCE_DIR_JUCE=$JuceSource"}
Get-ChildItem "$PSScriptRoot/build" -Recurse -Filter 'XMixing_resources.rc' -ErrorAction SilentlyContinue | Remove-Item # gerado; sem isso a versao mostrada pelo Windows fica velha
& $cmake @a; if($LASTEXITCODE){throw 'Falha ao configurar'}
& $cmake --build "$PSScriptRoot/build" --config $Configuration --parallel 4; if($LASTEXITCODE){throw 'Falha ao compilar'}
& (Join-Path (Split-Path $cmake) 'ctest.exe') --test-dir "$PSScriptRoot/build" -C $Configuration --output-on-failure; if($LASTEXITCODE){throw 'Falha nos testes'}
