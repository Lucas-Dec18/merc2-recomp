#!/bin/bash
# Reconstroi o recompilador, regenera o C++ (local/analysis/output), copia so os arquivos que mudaram
# para o clone do PS2Recomp e recompila o runner. Nada disso entra no git.
set -e
P=/c/dev/Ps2/PS2Recomp
R=/c/dev/Ps2/merc2-recomp
cd "$P"
powershell.exe -NoProfile -Command "Set-ExecutionPolicy -Scope Process Bypass -Force; & 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\Launch-VsDevShell.ps1' -Arch amd64 -HostArch amd64 -SkipAutomaticLocation *>\$null; Set-Location C:\dev\Ps2\PS2Recomp; cmake --build build --target ps2_recomp --parallel 6"
cd "$R"
"$P/build/ps2xRecomp/ps2_recomp.exe" local/analysis/merc2.toml > local/analysis/recomp_regen.log 2>&1
cd local/analysis/output
for f in *.cpp; do cmp -s "$f" "$P/ps2xRuntime/src/runner/$f" || { cp "$f" "$P/ps2xRuntime/src/runner/$f"; echo changed $f; }; done
cp ps2_recompiled_functions.h ps2_recompiled_stubs.h "$P/ps2xRuntime/include/"
powershell.exe -NoProfile -Command "Set-ExecutionPolicy -Scope Process Bypass -Force; & 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\Common7\Tools\Launch-VsDevShell.ps1' -Arch amd64 -HostArch amd64 -SkipAutomaticLocation *>\$null; Set-Location C:\dev\Ps2\PS2Recomp; cmake --build build --target ps2EntryRunner --parallel 6"
echo REGEN_BUILD_DONE
