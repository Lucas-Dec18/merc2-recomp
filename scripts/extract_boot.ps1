<#
Extrai da ISO do usuario SOMENTE o necessario para a recompilacao:
  - SYSTEM.CNF e o ELF de boot (BOOT2)        -> local/elf/
  - modulos IOP (pasta IRX, recursivo)        -> local/iop/
Nenhum asset (DATAPS2) e extraido. A saida fica em local/, ignorada pelo git.
Uso: .\scripts\extract_boot.ps1 [-Iso <caminho>]   (padrao: chave "iso" de config\local.toml)
#>
param([string]$Iso, [switch]$Full)
# -Full: extrai a ISO inteira para local\disc\ (raiz do disco: o runtime usa a pasta do ELF como cdrom0:).

$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot -Parent
if (-not $Iso) {
    $cfg = Join-Path $root 'config\local.toml'
    if (-not (Test-Path $cfg)) { throw "Sem -Iso e sem $cfg (copie config\local.example.toml)." }
    $m = Select-String -Path $cfg -Pattern '^\s*iso\s*=\s*"(.+)"' | Select-Object -First 1
    if (-not $m) { throw "Chave 'iso' ausente em $cfg" }
    $Iso = $m.Matches[0].Groups[1].Value
}
if (-not (Test-Path -LiteralPath $Iso)) { throw "ISO nao encontrada: $Iso" }

$fs = [IO.File]::OpenRead($Iso)
function Read-Bytes([uint32]$lba, [int64]$n) {
    $fs.Seek([int64]$lba * 2048, 'Begin') | Out-Null
    $buf = New-Object byte[] $n
    $got = 0
    while ($got -lt $n) { $r = $fs.Read($buf, $got, [int][Math]::Min($n - $got, 1MB)); if ($r -le 0) { break }; $got += $r }
    $buf
}
function Get-Entries([uint32]$lba, [uint32]$len) {
    $d = Read-Bytes $lba $len; $o = 0
    while ($o -lt $len) {
        $l = $d[$o]
        if ($l -eq 0) { $o = ([Math]::Floor($o / 2048) + 1) * 2048; continue }
        $nl = $d[$o + 32]
        if ($nl -gt 1) {
            $n = [Text.Encoding]::ASCII.GetString($d, $o + 33, $nl) -replace ';\d+$', ''
            [pscustomobject]@{ Name = $n; Lba = [BitConverter]::ToUInt32($d, $o + 2); Size = [BitConverter]::ToUInt32($d, $o + 10); IsDir = (($d[$o + 25] -band 2) -ne 0) }
        }
        $o += $l
    }
}
function Save-File($e, $dest) {
    New-Item -ItemType Directory -Force (Split-Path $dest) | Out-Null
    # Copia em blocos: arquivos do disco podem passar de 2 GB, o limite de um byte[] do .NET.
    $out = [IO.File]::Create($dest)
    try {
        $fs.Seek([int64]$e.Lba * 2048, 'Begin') | Out-Null
        $buf = New-Object byte[] (4MB)
        [int64]$left = $e.Size
        while ($left -gt 0) {
            $r = $fs.Read($buf, 0, [int][Math]::Min($left, $buf.Length))
            if ($r -le 0) { throw "Fim inesperado da ISO em $dest" }
            $out.Write($buf, 0, $r)
            $left -= $r
        }
    }
    finally { $out.Close() }
    "{0,10}  {1}" -f $e.Size, $dest.Substring($root.Length + 1)
}
function Save-Tree($dirEntry, $destDir) {
    foreach ($e in Get-Entries $dirEntry.Lba $dirEntry.Size) {
        if ($e.IsDir) { Save-Tree $e (Join-Path $destDir $e.Name) } else { Save-File $e (Join-Path $destDir $e.Name) }
    }
}

try {
    $pvd = Read-Bytes 16 2048
    if ([Text.Encoding]::ASCII.GetString($pvd, 1, 5) -ne 'CD001') { throw 'Nao e ISO9660.' }
    $rootLba = [BitConverter]::ToUInt32($pvd, 158); $rootLen = [BitConverter]::ToUInt32($pvd, 166)
    $rootEntries = @(Get-Entries $rootLba $rootLen)

    if ($Full) {
        Save-Tree ([pscustomobject]@{ Lba = $rootLba; Size = $rootLen }) (Join-Path $root 'local\disc')
        return
    }

    $cnfE = $rootEntries | Where-Object { $_.Name -eq 'SYSTEM.CNF' -and -not $_.IsDir } | Select-Object -First 1
    if (-not $cnfE) { throw 'SYSTEM.CNF nao encontrado.' }
    $cnf = [Text.Encoding]::ASCII.GetString((Read-Bytes $cnfE.Lba $cnfE.Size))
    if ($cnf -notmatch 'BOOT2\s*=\s*cdrom0:\\?([^;\r\n]+)') { throw 'BOOT2 nao encontrado no SYSTEM.CNF.' }
    $elfName = $Matches[1].Trim()

    Save-File $cnfE (Join-Path $root 'local\elf\SYSTEM.CNF')
    $elfE = $rootEntries | Where-Object { $_.Name -eq $elfName -and -not $_.IsDir } | Select-Object -First 1
    if (-not $elfE) { throw "ELF '$elfName' nao encontrado na raiz." }
    Save-File $elfE (Join-Path $root "local\elf\$elfName")

    $irx = $rootEntries | Where-Object { $_.Name -eq 'IRX' -and $_.IsDir } | Select-Object -First 1
    if ($irx) { Save-Tree $irx (Join-Path $root 'local\iop') } else { Write-Warning 'Pasta IRX nao encontrada.' }
}
finally { $fs.Close() }
