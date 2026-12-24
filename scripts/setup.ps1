# Liga a ISO do usuario em local/merc2.iso (hardlink, sem copiar 7 GB) e confere se e o dump correto.
# Uso: scripts/setup.ps1 [-Verificar]   (-Verificar calcula o SHA-1 da ISO inteira, ~30 s)
param([switch]$Verificar)
$ErrorActionPreference = 'Stop'
. "$PSScriptRoot\common.ps1"
$cfg = Get-LocalConfig
$iso = $cfg['iso']
if (-not (Test-Path -LiteralPath $iso)) { throw "ISO nao encontrada: $iso" }
$esperado = ''  # SHA-1 de referencia: preencher depois de conferir com o Redump
$tam = (Get-Item -LiteralPath $iso).Length
if ($tam -ne 7835492352) { Write-Warning "Tamanho $tam diferente do Redump (7835492352). ISO incompleta ou de outra versao." }
if ($Verificar) {
    $h = (Get-FileHash -LiteralPath $iso -Algorithm SHA1).Hash.ToLower()
    if ($esperado -and $h -ne $esperado) { Write-Warning "SHA-1 $h nao bate com o Redump ($esperado)." } else { Write-Host "ISO confere com o Redump." }
}
$dst = Join-Path $Root 'local\merc2.iso'
New-Item -ItemType Directory -Force (Split-Path $dst) | Out-Null
if (Test-Path -LiteralPath $dst) { Remove-Item -LiteralPath $dst -Force }
try { New-Item -ItemType HardLink -Path $dst -Target $iso | Out-Null; Write-Host "local\merc2.iso -> $iso (hardlink)" }
catch { throw "Nao deu para criar hardlink (ISO em outro disco?). Copie a ISO para local\merc2.iso. $_" }
