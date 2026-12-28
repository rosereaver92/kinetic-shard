param(
    [ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Tag='duel'
)
$ErrorActionPreference='Stop'
$root=(Split-Path -Parent $PSScriptRoot)
$ffmpeg=(Get-Command ffmpeg.exe -CommandType Application -ErrorAction Stop).Source
$probe=(Get-Command ffprobe.exe -CommandType Application -ErrorAction Stop).Source
if(!(Test-Path -LiteralPath (Join-Path $root 'build'))){ New-Item -ItemType Directory -Path (Join-Path $root 'build') | Out-Null }
function New-VideoProcess([string]$Command,[string]$Arguments,[bool]$Producer) {
    $spec = [System.Diagnostics.ProcessStartInfo]::new()
    $spec.FileName=$Command
    $spec.Arguments=$Arguments
    $spec.WorkingDirectory=$root
    $spec.UseShellExecute=$false
    $spec.CreateNoWindow=$true
    $spec.WindowStyle=[System.Diagnostics.ProcessWindowStyle]::Hidden
    $spec.RedirectStandardOutput=$Producer
    $spec.RedirectStandardInput= !$Producer
    return [System.Diagnostics.Process]::Start($spec)
}
# Only the game's final RGBA render target goes to the encoder. No screen grab.
$flags = "-hide_banner -loglevel error -y -f rawvideo -pixel_format rgba -video_size 1920x1080 -framerate 60 -i pipe:0 -an -filter_threads 2 -c:v libx264 -preset veryfast -crf 17 -threads 4 -pix_fmt yuv420p -colorspace bt709 -color_primaries bt709 -color_trc bt709 -vf scale=out_color_matrix=bt709 build\$Tag-video.mp4"
$encoder=New-VideoProcess $ffmpeg $flags $false
try {
    $game=New-VideoProcess (Join-Path $root 'bin\KineticShard.exe') "--test film --tag $Tag" $true
    try {
        $game.StandardOutput.BaseStream.CopyTo($encoder.StandardInput.BaseStream,1048576)
        $game.WaitForExit()
        if($game.ExitCode -ne 0){
            Get-Content -LiteralPath (Join-Path $root "evidence\$Tag.log") -Tail 10
            throw "Duel rendering failed with exit $($game.ExitCode)"
        }
    } finally { $game.StandardOutput.Close(); $game.Dispose() }
} finally {
    $encoder.StandardInput.Close()
    $encoder.WaitForExit()
}
if($encoder.ExitCode -ne 0){throw 'Video encoding failed'}
$encoder.Dispose()
$final=Join-Path $root "evidence\$Tag.mp4"
& $ffmpeg -hide_banner -loglevel error -y -i (Join-Path $root "build\$Tag-video.mp4") -i (Join-Path $root "build\$Tag.wav") -map 0:v -map 1:a -c:v copy -c:a aac -b:a 144k -movflags +faststart $final
if($LASTEXITCODE -ne 0){throw 'Sound multiplexing failed'}
$info=(& $probe -v error -show_entries stream=codec_type,codec_name,width,height,avg_frame_rate,duration,nb_frames -of json $final | ConvertFrom-Json)
if($info.streams.Count -ne 2 -or $info.streams[0].nb_frames -ne '1560' -or $info.streams[0].avg_frame_rate -ne '60/1'){throw 'Incomplete video'}
$info | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath (Join-Path $root "evidence\$Tag-video.json") -Encoding utf8
Get-Item -LiteralPath $final | Select-Object Name,Length
