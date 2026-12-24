# Funcoes comuns dos scripts (le config/local.toml e prepara o ambiente de compilacao).
$Root = Resolve-Path "$PSScriptRoot\.."

function Get-LocalConfig {
    $f = Join-Path $Root 'config\local.toml'
    if (-not (Test-Path $f)) { throw "Falta config/local.toml (copie de config/local.example.toml)." }
    $cfg = @{}
    foreach ($l in Get-Content $f -Encoding UTF8) {
        if ($l -match '^\s*(\w+)\s*=\s*"(.*)"\s*$') { $cfg[$matches[1]] = $matches[2] }
    }
    return $cfg
}

function Enter-BuildEnv {
    chcp 65001 > $null
    $vs = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\Launch-VsDevShell.ps1'
    if (-not (Test-Path $vs)) { $vs = (Get-ChildItem 'C:\Program Files*\Microsoft Visual Studio\*\*\Common7\Tools\Launch-VsDevShell.ps1' | Select-Object -First 1).FullName }
    & $vs -Arch amd64 -HostArch amd64 -SkipAutomaticLocation | Out-Null
    $env:PATH = "C:\Program Files\LLVM\bin;$env:LOCALAPPDATA\Programs\Python\Python313;$env:PATH"
}
