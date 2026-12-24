# Compila e instala o ReXGlue SDK (clone em local\refs\rexglue-sdk) com o clang do LLVM e o ambiente do VS BuildTools 2022.
param([string]$Sdk = "$PSScriptRoot\..\local\refs\rexglue-sdk")
$ErrorActionPreference = 'Stop'
chcp 65001 > $null
& 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\Launch-VsDevShell.ps1' -Arch amd64 -HostArch amd64 -SkipAutomaticLocation | Out-Null
$env:PATH = "C:\Program Files\LLVM\bin;$env:LOCALAPPDATA\Programs\Python\Python313;$env:PATH"
Set-Location $Sdk
cmake --preset win-amd64
if ($LASTEXITCODE) { exit $LASTEXITCODE }
cmake --build out/build/win-amd64 --config RelWithDebInfo --target install
exit $LASTEXITCODE
