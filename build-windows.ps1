# Needs Visual Studio 2022 with "Desktop development with C++" (includes CMake)
$ErrorActionPreference = "Stop"; Set-Location $PSScriptRoot
Register-PackageSource -ProviderName NuGet -Name nugetRepository -Location https://www.nuget.org/api/v2 -Force | Out-Null
Install-Package Microsoft.Web.WebView2 -Scope CurrentUser -RequiredVersion 1.0.1901.177 -Source nugetRepository -Force | Out-Null
cmake -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --target VoxBox_VST3 VoxBox_Standalone
Write-Host "App:     build\VoxBox_artefacts\Release\Standalone\VoxBox.exe"
Write-Host "Plug-in: copy build\VoxBox_artefacts\Release\VST3\VoxBox.vst3 to C:\Program Files\Common Files\VST3"
