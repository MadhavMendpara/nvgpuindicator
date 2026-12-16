param([switch]$Tests, [switch]$TestsOnly, [switch]$CheckTray)
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    $zig = '.\.tools\ziglang\zig.exe'
    if (!(Test-Path -LiteralPath $zig)) {
        $zig = (Get-Command zig.exe).Source
    }
    New-Item -ItemType Directory -Force bin | Out-Null
    $flags = @('cc','-x','c++','-std=c++17','-Os','-s','-Wall','-Wextra',
        '-fno-exceptions','-fno-rtti','-target','x86_64-windows-gnu')
    if ($Tests -or $TestsOnly) {
        & $zig @flags tests/check.cpp -lcfgmgr32 -o bin/check.exe
        if ($LASTEXITCODE) { throw 'Diagnostic build failed' }
        & .\bin\check.exe
        if ($LASTEXITCODE) { throw 'Diagnostic failed' }
    }
    if ($CheckTray) {
        & $zig @flags tests/tray-check.cpp -lshell32 -lgdi32 -luser32 -ladvapi32 -o bin/tray-check.exe
        if ($LASTEXITCODE) { throw 'Tray test build failed' }
        & .\bin\tray-check.exe
        if ($LASTEXITCODE) { throw 'Tray check failed. Is GPU Indicator running?' }
    } elseif (!$TestsOnly) {
        if (Get-Process GPUIndicator -ErrorAction SilentlyContinue) {
            throw 'Exit GPU Indicator from its tray menu before rebuilding.'
        }
        & $zig @flags src/tray.cpp -lcfgmgr32 -luser32 -lgdi32 -lshell32 -ladvapi32 '-Wl,--subsystem,windows' -o bin/GPUIndicator.exe
        if ($LASTEXITCODE) { throw 'Tray build failed' }
        Get-Item bin/GPUIndicator.exe | Select-Object FullName, Length
    }
} finally {
    Pop-Location
}
