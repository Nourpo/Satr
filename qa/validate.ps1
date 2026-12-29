# Copyright (C) 2026 Nourpo
# SPDX-License-Identifier: GPL-3.0-only

param(
    [Parameter(Mandatory=$true)][string]$Result,
    [ValidateSet('Any','Top','Bottom')][string]$Placement = 'Any'
)

# For the unshifted sample.srt or either embedded.mkv text track.
# Native stdout is read as bytes to work on both Windows PowerShell and pwsh.
$ErrorActionPreference = 'Stop'
function Assert-SatrResult([bool]$Ok, [string]$Description) {
    if (-not $Ok) { throw "FAIL  $Description" }
    Write-Output "PASS  $Description"
}

$file = (Get-Item -LiteralPath $Result).FullName
$probe = & ffprobe -v error -count_frames -show_entries 'stream=codec_type,codec_name,width,height,r_frame_rate,nb_read_frames,channels:stream_tags=language:format=format_name,duration' -of json -i $file
if ($LASTEXITCODE -ne 0) { throw "ffprobe could not inspect $file" }
$info = $probe | ConvertFrom-Json
$video = @($info.streams | Where-Object codec_type -eq 'video')
$audio = @($info.streams | Where-Object codec_type -eq 'audio')
$subs = @($info.streams | Where-Object codec_type -eq 'subtitle')
$duration = [double]::Parse($info.format.duration, [Globalization.CultureInfo]::InvariantCulture)
Assert-SatrResult ($info.format.format_name -match '\bmp4\b' -and $duration -ge 4.9 -and $duration -le 5.2) "MP4, duration $duration seconds"
Assert-SatrResult ($video.Count -eq 1 -and $video[0].codec_name -eq 'h264') 'One H.264 video stream'
Assert-SatrResult ($video[0].width -eq 640 -and $video[0].height -eq 360 -and $video[0].r_frame_rate -eq '25/1') '640x360 at 25 fps'
$frames = [int]$video[0].nb_read_frames
# MKV remuxing can offset the start of the first video frame by one frame.
Assert-SatrResult ($frames -ge 125 -and $frames -le 126) "$frames frames decoded"
Assert-SatrResult ($audio.Count -eq 2 -and $subs.Count -eq 0) 'Two audio tracks and no subtitle stream'
Assert-SatrResult ($audio[0].tags.language -eq 'ara' -and $audio[1].tags.language -eq 'eng') 'Arabic and English audio metadata retained'
Assert-SatrResult ([int]$audio[0].nb_read_frames -gt 0 -and [int]$audio[1].nb_read_frames -gt 0) "Both audio streams decode ($($audio[0].codec_name), $($audio[1].codec_name))"

# Decode the MP4 video alone, at about 0.5, 1.5, 2.5, 3.5 and 4.5 seconds.
$arg = '-nostdin -v error -i "' + $file + '" -map 0:v:0 -an -sn -dn -vf "select=eq(n\,12)+eq(n\,37)+eq(n\,62)+eq(n\,87)+eq(n\,112),scale=320:180:flags=area" -fps_mode passthrough -pix_fmt gray -f rawvideo pipe:1'
$process = New-Object System.Diagnostics.Process
$process.StartInfo.FileName = (Get-Command ffmpeg.exe).Source
$process.StartInfo.Arguments = $arg
$process.StartInfo.UseShellExecute = $false
$process.StartInfo.CreateNoWindow = $true
$process.StartInfo.RedirectStandardOutput = $true
$memory = New-Object System.IO.MemoryStream
try {
    [void]$process.Start()
    $process.StandardOutput.BaseStream.CopyTo($memory)
    $process.WaitForExit()
    if ($process.ExitCode -ne 0) { throw 'ffmpeg frame decoding failed' }
    $pixels = $memory.ToArray()
} finally {
    $memory.Dispose()
    $process.Dispose()
}
$stride = 320*180
Assert-SatrResult ($pixels.Length -eq 5*$stride) 'Five complete grayscale frames'
$upper = @(0,0,0,0,0)
$lower = @(0,0,0,0,0)
$different = 0
for ($i=0; $i -lt $stride; $i++) {
    for ($n=0; $n -lt 5; $n++) {
        if ($pixels[$n*$stride+$i] -gt 125) {
            if ($i -lt $stride/2) { $upper[$n]++ } else { $lower[$n]++ }
        }
    }
    if ([Math]::Abs([int]$pixels[$stride+$i] - [int]$pixels[3*$stride+$i]) -gt 45) { $different++ }
}
foreach ($n in 0,2,4) {
    Assert-SatrResult (($upper[$n]+$lower[$n]) -le 3) "No visible text at $n.5 s"
}
foreach ($n in 1,3) {
    $count = $lower[$n] + $upper[$n]
    Assert-SatrResult ($count -gt 30 -and $count -lt $stride/4) "Burned caption pixels at $n.5 s (top $($upper[$n]), bottom $($lower[$n]))"
    if ($Placement -eq 'Top') { Assert-SatrResult ($upper[$n] -gt $lower[$n]) 'Text in upper half' }
    if ($Placement -eq 'Bottom') { Assert-SatrResult ($lower[$n] -gt $upper[$n]) 'Text in lower half' }
}
Assert-SatrResult ($different -gt 30) 'The two captions have different visible glyphs'
