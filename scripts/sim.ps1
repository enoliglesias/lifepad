# Configures (first run only), builds, tests and launches the simulator from any PowerShell.
$ErrorActionPreference = 'Stop'

$root = Split-Path -Parent $PSScriptRoot
$vcvars = 'C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat'
if (-not (Test-Path $vcvars)) {
    throw "Visual Studio Build Tools 2022 not found at '$vcvars'. Install the 'Desktop development with C++' workload."
}

# vcvars64 only affects the cmd process that runs it, so the steps live in a temporary batch file.
# Nested quotes inside `cmd /c "..."` break on paths with spaces, which a batch file avoids.
$batch = Join-Path ([IO.Path]::GetTempPath()) 'lifepad_sim.cmd'
@"
@echo off
call "$vcvars" >nul 2>&1
cd /d "$root"
if not exist build\build.ninja ( cmake -S sim -B build -G Ninja || exit /b 1 )
cmake --build build || exit /b 1
ctest --test-dir build --output-on-failure || exit /b 1
build\bin\lifepad_sim.exe
"@ | Set-Content -Path $batch -Encoding ASCII

try {
    cmd /c "`"$batch`""
    exit $LASTEXITCODE
} finally {
    Remove-Item $batch -ErrorAction SilentlyContinue
}
