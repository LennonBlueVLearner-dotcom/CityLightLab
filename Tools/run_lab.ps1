param(
    [string]$Zig = "",
    [switch]$Pictures
)
$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $PSScriptRoot
Push-Location -LiteralPath $Root
try {
    New-Item -ItemType Directory -Force -Path .work | Out-Null
    $Include = 'Plugins/CityLight/Source/CityLight/Public'
    $Source = 'Tools/preview.cpp'
    $Exe = '.work/preview.exe'
    if ($Zig) {
        & $Zig cc -x c++ -std=c++17 -O3 -fno-exceptions -fno-rtti "-I$Include" $Source -o $Exe
    } elseif (Get-Command cl.exe -ErrorAction SilentlyContinue) {
        & cl.exe /nologo /std:c++17 /O2 /EHsc "/I$Include" $Source /Fo.work/preview.obj "/Fe$Exe"
    } elseif (Get-Command clang++.exe -ErrorAction SilentlyContinue) {
        & clang++.exe -std=c++17 -O3 "-I$Include" $Source -o $Exe
    } elseif (Get-Command g++.exe -ErrorAction SilentlyContinue) {
        & g++.exe -std=c++17 -O3 "-I$Include" $Source -o $Exe
    } elseif (Get-Command zig.exe -ErrorAction SilentlyContinue) {
        & zig.exe cc -x c++ -std=c++17 -O3 -fno-exceptions -fno-rtti "-I$Include" $Source -o $Exe
    } else {
        throw "Use a Visual Studio x64 Developer PowerShell or provide -Zig <path to zig.exe>."
    }
    if ($LASTEXITCODE -ne 0) { throw 'C++ build failed.' }
    & python Tools/verify.py --exe $Exe --output .work/retest
    if ($LASTEXITCODE -ne 0) { throw 'Test failure.' }
    if ($Pictures) {
        & python Tools/study_v4.py --exe $Exe --pictures
        if ($LASTEXITCODE -ne 0) { throw 'V4 study failed.' }
        & python Tools/study_v3.py --exe $Exe --pictures --cpu
        if ($LASTEXITCODE -ne 0) { throw 'V3 study failed.' }
        & python Tools/comparisons.py --exe $Exe --output .work/retest/V2
        if ($LASTEXITCODE -ne 0) { throw 'Render failed.' }
    }
    Write-Output 'Tests completed in .work/retest.'
} finally {
    Pop-Location
}
