# Teste automatico com fotos da janela: roda o jogo -Segundos (janela "MERC2 TESTE <Nome>", mudo) e captura
# PNGs nos instantes de -Fotos (segundos desde a abertura) em local/run/<Nome>_<t>.png.
# Uso: scripts/teste.ps1 -Nome t1 -Segundos 90 -Fotos 30,60,85 [-- --opcao=valor ...]
# Variaveis MERC2X_* do ambiente atual (ex.: MERC2X_AUTOINPUT) passam para o jogo.
param([string]$Nome = 'teste', [int]$Segundos = 60, [string]$Fotos = "",
      [Parameter(ValueFromRemainingArguments = $true)][string[]]$Extra)
$ErrorActionPreference = 'Stop'
$root = Resolve-Path "$PSScriptRoot\.."
$t0 = Get-Date
$j = Start-Job -ArgumentList $root, $Nome, $Segundos, $Extra -ScriptBlock {
    param($r, $n, $s, $x)
    & powershell -NoProfile -ExecutionPolicy Bypass -File "$r\scripts\rodar.ps1" -Nome $n -Segundos $s @x
}
foreach ($t in ($Fotos -split "[, ]+" | Where-Object { $_ } | ForEach-Object { [int]$_ } | Sort-Object)) {
    $espera = $t - ((Get-Date) - $t0).TotalSeconds
    if ($espera -gt 0) { Start-Sleep -Milliseconds ([int]($espera * 1000)) }
    & powershell -NoProfile -ExecutionPolicy Bypass -File "$root\scripts\captura.ps1" "$root\local\run\${Nome}_$t.png" merc2 | Out-Null
}
Wait-Job $j | Out-Null
Receive-Job $j
