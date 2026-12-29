# Copyright (C) 2026 Nourpo
# SPDX-License-Identifier: GPL-3.0-only

param([string]$Out="$PSScriptRoot\Satr-Blood.exe", [switch]$Console)
$ErrorActionPreference='Stop'
$env:BLOOD_CPU='generic'
function Assert-Tool {
    if ($LASTEXITCODE -ne 0) { throw "Tool failed ($LASTEXITCODE)" }
}
Push-Location $PSScriptRoot
try {
    $work=Join-Path $PSScriptRoot 'target'
    $obj=Join-Path $work ('ir-'+[Guid]::NewGuid().ToString('N'))
    New-Item -Path $work -ItemType Directory -Force | Out-Null
    blood check
    Assert-Tool
    blood build --emit-ir -o $obj
    Assert-Tool
    foreach($src in @('platform','win')) {
        if (Test-Path "$src.cpp") {
            $f=Join-Path $work "$src.o"
            if (!(Test-Path $f) -or (Get-Item $f).LastWriteTimeUtc -lt (Get-Item "$src.cpp").LastWriteTimeUtc) {
                & clang++.exe -std=c++17 -O2 -c "$src.cpp" -o $f
                Assert-Tool
            }
        }
    }
    & windres.exe -i satr.rc -O coff -o "$work\icons.o"
    Assert-Tool
    Push-Location $obj
    try {
        & clang-23.exe --target=x86_64-w64-windows-gnu -c -O1 -Wno-override-module (Get-ChildItem -File *.ll).Name
        Assert-Tool
        $mode=if ($Console) {'-mconsole'} else {'-mwindows'}
        & clang++.exe -static $mode -s -o $Out (Get-ChildItem -File *.o).Name (Get-ChildItem -File "$work\*.o").FullName blood0.res '-Wl,--stack,16777216' -lgdiplus -lcomdlg32 -lshell32 -ldwmapi -lole32 -lgdi32 -luser32 -luuid -lsynchronization -lbcrypt -lws2_32
        Assert-Tool
    } finally { Pop-Location }
} finally { Pop-Location }
