<#
Compila o C++ gerado (local/analysis/output) junto com o runtime do PS2Recomp.
O PS2Recomp compila tudo que estiver em ps2xRuntime/src/runner e espera os headers gerados em
ps2xRuntime/include, entao o script copia a saida do recompilador para la (clone local, fora do repo)
e roda o alvo ps2EntryRunner. Nada disso entra no git.
Uso: .\scripts\build_runner.ps1 [-Ps2Recomp <pasta do PS2Recomp>] [-Jobs N]
#>
param(
    [string]$Ps2Recomp = (Join-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) 'PS2Recomp'),
    [int]$Jobs = 0,
    [switch]$Reconfigure   # RelWithDebInfo + sem LTO: link rapido para iterar
)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
$gen  = Join-Path $root 'local\analysis\output'
if (-not (Test-Path $gen)) { throw "Sem saida do recompilador em $gen. Rode ps2_recomp primeiro." }

Set-ExecutionPolicy -Scope Process -ExecutionPolicy Bypass -Force
# Console em UTF-8: o cl.exe (so tem pt-BR instalado) imprime o prefixo do /showIncludes
# ("Observacao: incluindo arquivo:") na codepage do console. O CMake grava esse prefixo em UTF-8 no
# rules.ninja; com codepage 850 os bytes nao batem, o ninja registra 0 dependencias de header e
# objetos ficam com layout de classe antigo -> corrupcao de memoria. Forcar 65001 em todo build.
chcp 65001 | Out-Null
& 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\Launch-VsDevShell.ps1' -Arch amd64 -HostArch amd64 -SkipAutomaticLocation *>$null

$runner  = Join-Path $Ps2Recomp 'ps2xRuntime\src\runner'
$include = Join-Path $Ps2Recomp 'ps2xRuntime\include'

Write-Host "== copiando codigo gerado para $runner"
robocopy $gen $runner *.cpp /MIR /NFL /NDL /NJH /NJS /NP | Out-Null
if ($LASTEXITCODE -ge 8) { throw "robocopy falhou ($LASTEXITCODE)" }
Copy-Item (Join-Path $gen 'ps2_recompiled_functions.h') $include -Force
Copy-Item (Join-Path $gen 'ps2_recompiled_stubs.h') $include -Force

# Microprogramas do VU1 compilados (gerados pelo runtime com PS2X_VU_AOT_EMIT=local\vu1aot). Derivados do jogo:
# ficam so em local/ e na pasta src/vu1aot do clone local.
$vuAot = Join-Path $root 'local\vu1aot'
$vuAotDst = Join-Path $Ps2Recomp 'ps2xRuntime\src\vu1aot'
if (Test-Path $vuAot) {
    New-Item -ItemType Directory -Force $vuAotDst | Out-Null
    robocopy $vuAot $vuAotDst vu1aot_*.cpp /MIR /NFL /NDL /NJH /NJS /NP | Out-Null
    if ($LASTEXITCODE -ge 8) { throw "robocopy vu1aot falhou ($LASTEXITCODE)" }
}

Write-Host "== compilando ps2EntryRunner"
Set-Location $Ps2Recomp
if ($Reconfigure) {
    Write-Host "== reconfigurando: RelWithDebInfo, sem LTO"
    $ErrorActionPreference = 'Continue'
    & cmake -S . -B build -DCMAKE_BUILD_TYPE=RelWithDebInfo -DPS2X_ENABLE_LTO=OFF 2>&1 | ForEach-Object { "$_" }
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    $ErrorActionPreference = 'Stop'
}
$args = @('--build', 'build', '--target', 'ps2EntryRunner')
if ($Jobs -gt 0) { $args += @('--parallel', $Jobs) } else { $args += '--parallel' }
# O CMake escreve avisos normais no stderr (ex.: "GLOB mismatch!"); nao tratar como erro fatal.
$ErrorActionPreference = 'Continue'
& cmake @args 2>&1 | ForEach-Object { "$_" }
exit $LASTEXITCODE

