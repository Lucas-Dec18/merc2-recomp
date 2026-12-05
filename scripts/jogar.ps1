<#
Abre o jogo para teste manual numa janela chamada "Mercenaries 2 - JOGAR".
Usa o ps2EntryRunner do clone local do PS2Recomp e a ISO informada (BYO ISO, nada vai ao repo).
Uso: .\scripts\jogar.ps1 -Iso <caminho da sua ISO> [-Elf <SLUS_216.50 extraido>]
Teclas: Enter=Start, K/X/Espaco=X, L/C/Esc=Bola, J/Z=Quadrado, I/V=Triangulo, setas=direcional, Q/E=L1/R1.
#>
param(
    [Parameter(Mandatory = $true)][string]$Iso,
    [string]$Elf = (Join-Path (Split-Path $PSScriptRoot -Parent) 'local\disc\SLUS_216.50'),
    # Por padrao, o PS2Recomp fica numa pasta irma deste repositorio.
    [string]$Runner = (Join-Path (Split-Path (Split-Path $PSScriptRoot -Parent) -Parent) 'PS2Recomp\build\ps2xRuntime\ps2EntryRunner.exe')
)
$ErrorActionPreference = 'Stop'
$runDir = Join-Path (Split-Path $PSScriptRoot -Parent) ('local\run\jogar_' + (Get-Date -Format 'yyyyMMdd_HHmmss'))
New-Item -ItemType Directory -Force $runDir | Out-Null
# Copia o executavel (na mesma pasta, por causa das DLLs) para que um novo build nao seja bloqueado.
$exe = Join-Path (Split-Path $Runner -Parent) 'ps2EntryRunner_jogar.exe'  # DLLs ficam ao lado do runner
Copy-Item $Runner $exe
$env:PS2X_CD_IMAGE = $Iso
$env:PS2X_WINDOW_TITLE = 'JOGAR'
Set-Location $runDir
Start-Process -FilePath $exe -ArgumentList "`"$Elf`"" -WorkingDirectory $runDir -RedirectStandardError (Join-Path $runDir 'oe.txt') -RedirectStandardOutput (Join-Path $runDir 'out.txt')
Write-Host "Jogo aberto (janela 'Mercenaries 2 - JOGAR'). Log em $runDir"
