# Roda o jogo recompilado. Cada execucao usa sua propria pasta em local/run/<Nome> (logs, saves, cache).
# Uso: scripts/rodar.ps1 [-Nome teste1] [-Segundos 60] [-Config RelWithDebInfo] [-- --opcao=valor ...]
# -Segundos > 0: fecha o jogo depois desse tempo (para testes automaticos).
param([string]$Nome = 'jogo', [int]$Segundos = 0, [string]$Config = 'RelWithDebInfo',
      [Parameter(ValueFromRemainingArguments = $true)][string[]]$Extra)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\common.ps1"
$exe = Join-Path $Root "out\build\win-amd64\$Config\merc2.exe"
if (-not (Test-Path $exe)) { throw "Compile antes: scripts/build.ps1 -Config $Config" }
$iso = Join-Path $Root 'local\merc2.iso'
if (-not (Test-Path $iso)) { & "$PSScriptRoot\setup.ps1" }
$dir = Join-Path $Root "local\run\$Nome"
New-Item -ItemType Directory -Force $dir | Out-Null
$args2 = @("--title.game_root=`"$iso`"", "--app.root=`"$dir`"", '--runtime.title_memory_mb=0')
# GPU: Vulkan por padrao. No D3D12 do ReXGlue a agua sai errada (fundo do mar visivel + "espetos");
# no Vulkan fica igual ao Xenia Canary, com o mesmo desempenho. Para testar D3D12: -- --gpu.driver=d3d12
if (-not ($Extra -match '^--gpu\.driver=')) { $args2 += '--gpu.driver=vulkan' }
if ($Extra) { $args2 += $Extra }
# Contadores por quadro (FPS etc.) sempre em local/run/<Nome>/counters.csv (caminho com espaco precisa de aspas).
$args2 += "--perf.counters_csv=`"$dir\counters.csv`""
# Testes automaticos (-Segundos) saem sem som (som fica para depois).
if ($Segundos -gt 0 -and -not $env:MERC2X_SOM) { $args2 += '--apu.mute=true' }  # MERC2X_SOM=1: teste com som
# Para jogar: teclado + mouse tambem valem como controle (WASD, setas, Espaco=A, Enter=Start, Q/E=gatilhos).
if ($Segundos -eq 0) { $args2 += '--hid.mnk_mode=true' }
# Janela sempre com nome proprio: testes "MERC2 TESTE <Nome>"; jogo "Mercenaries 2 (recomp)".
if ($Segundos -gt 0) { $args2 += "--ui.title=`"MERC2 TESTE $Nome`"" } else { $args2 += '--ui.title="Mercenaries 2 (recomp)"' }
$p = Start-Process -FilePath $exe -ArgumentList $args2 -WorkingDirectory $dir -PassThru `
     -RedirectStandardOutput "$dir\stdout.txt" -RedirectStandardError "$dir\stderr.txt"
if ($Segundos -gt 0) {
    if (-not $p.WaitForExit($Segundos * 1000)) { Stop-Process -Id $p.Id -Force; Write-Host "encerrado apos $Segundos s" }
    else { Write-Host "saiu sozinho, codigo $($p.ExitCode)" }
} else { $p.WaitForExit(); Write-Host "saiu, codigo $($p.ExitCode)" }
