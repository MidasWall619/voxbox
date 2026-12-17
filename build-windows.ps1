# Needs Visual Studio 2022 with "Desktop development with C++" (includes CMake)
$ErrorActionPreference = "Stop"; Set-Location $PSScriptRoot
cmake -B build -A x64
if ($LASTEXITCODE) { exit $LASTEXITCODE }
cmake --build build --config Release --target VoxBox_VST3 VoxBox_Standalone --parallel
if ($LASTEXITCODE) { exit $LASTEXITCODE }
Write-Host "App:     build\VoxBox_artefacts\Release\Standalone\VoxBox.exe"
Write-Host "Plug-in: copy build\VoxBox_artefacts\Release\VST3\VoxBox.vst3 to C:\Program Files\Common Files\VST3"
