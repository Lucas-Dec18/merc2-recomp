# Configura e compila o projeto (roda o codegen do ReXGlue antes, se o XEX/manifesto mudou).
# Uso: scripts/build.ps1 [-Config RelWithDebInfo|Debug|Release] [-Limpo]
param([string]$Config = 'RelWithDebInfo', [switch]$Limpo)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\common.ps1"
$cfg = Get-LocalConfig
if (-not (Test-Path (Join-Path $Root 'local\merc2.iso'))) { & "$PSScriptRoot\setup.ps1" }
Enter-BuildEnv
Set-Location $Root
if ($Limpo) { Remove-Item -Recurse -Force out\build\win-amd64 -ErrorAction SilentlyContinue }
cmake --preset win-amd64 "-DCMAKE_PREFIX_PATH=$($cfg['sdk'])"
if ($LASTEXITCODE) { exit $LASTEXITCODE }
cmake --build out/build/win-amd64 --config $Config
$rc = $LASTEXITCODE
# DLL de GPU do SDK com correcoes proprias (agua: resolve k_16_16; ver tools/dxbcfix), se compilada (local/refs/build_gpu.ps1).
foreach ($nome in "rexgpu-xenos-d3d12rd.dll", "rexgpu-xenos-vulkanrd.dll") {
    $gpu = Join-Path $Root "local\refs\rexglue-sdk\out\win-amd64\$Config\$nome"
    if ($Config -eq "RelWithDebInfo" -and (Test-Path $gpu)) { Copy-Item $gpu (Join-Path $Root "out\build\win-amd64\$Config") -Force; Write-Host "DLL de GPU corrigida copiada: $nome" }
}
exit $rc
