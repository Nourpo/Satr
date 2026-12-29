# Copyright (C) 2026 Nourpo
# SPDX-License-Identifier: GPL-3.0-only

param(
    [Parameter(Mandatory)][string]$MediaDir,
    [string]$Compiler = 'ISCC.exe',
    [string]$OutDir = "$PSScriptRoot\out"
)

$ErrorActionPreference = 'Stop'
$media = (Get-Item -LiteralPath $MediaDir).FullName
$app = Join-Path $PSScriptRoot '..\satr\Satr-Blood.exe'
if (-not (Test-Path -LiteralPath $app -PathType Leaf)) {
    throw 'Build the application using satr\build.ps1 before packaging.'
}

# Files from the unmodified Gyan FFmpeg 9.0.2 Essentials archive.
$expected = @{
    'bin\ffmpeg.exe'  = '3256173F3F8BFFD7DF12227C68ADF68025EDB1832273A9530688A7BB1ED8EDEC'
    'bin\ffprobe.exe' = 'F0D36ECBBDD3BCFAC3EFA078C96C7271C2E68B3810595552AC3B7F17E9A65C52'
    'LICENSE'         = '8CEB4B9EE5ADEDDE47B31E975C1D90C73AD27B6B165A1DCD80C7C545EB65B903'
    'README.txt'      = '0342DE6BB39DD421CBEC2C00D89AD274B640D75AD3F2CAB09FFD647CE2D8F949'
}
foreach ($entry in $expected.GetEnumerator()) {
    $file = Join-Path $media $entry.Key
    if ((Get-FileHash -LiteralPath $file -Algorithm SHA256).Hash -ne $entry.Value) {
        throw "Unexpected FFmpeg package file: $file"
    }
}

$dest = (New-Item -ItemType Directory -Path $OutDir -Force).FullName
& $Compiler '/Q' "/DMediaDir=$media" "/O$dest" "$PSScriptRoot\Satr.iss"
if ($LASTEXITCODE -ne 0) { throw "Inno Setup failed ($LASTEXITCODE)" }
Get-FileHash -LiteralPath (Join-Path $dest 'Satr-Setup.exe') -Algorithm SHA256
