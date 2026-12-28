param(
    [Parameter(Mandatory=$true)][string]$PresentMon,
    [ValidatePattern('^[a-zA-Z0-9_-]+$')][string]$Tag='present',
    [ValidateRange(91,300000)][int]$Frames=1080,
    [switch]$FrameGeneration,
    [switch]$InlineSkin,
    [switch]$Adaptive,
    [switch]$Visible,
    [switch]$FullDisplay,
    [ValidateRange(1,300)][int]$Seconds=120,
    [switch]$Sync
)
$ErrorActionPreference='Stop'
if($FullDisplay -and $Visible){throw 'Choose either a small window or the full display.'}
if(!$FullDisplay -and !$Visible){throw 'Select -Visible for a small window or -FullDisplay for an attended borderless run.'}
if($Adaptive -and $InlineSkin){throw 'Choose one queue policy.'}
if($FullDisplay -and !$PSBoundParameters.ContainsKey('Frames')){$Frames=300000}
if($Visible){$Seconds=11}
$root=(Split-Path -Parent $PSScriptRoot)
$tool=(Resolve-Path -LiteralPath $PresentMon).Path
$sig=Get-AuthenticodeSignature -LiteralPath $tool
if ($sig.Status -ne 'Valid' -or $sig.SignerCertificate.Subject -notmatch 'Intel Corporation') {throw 'Expected the signed Intel PresentMon console executable.'}
$exe=Join-Path $root 'bin\KineticShard.exe'
$arguments=@('--test','bench','--tag',$Tag,'--frames',$Frames,'--warmup','90')
if ($FrameGeneration) {$arguments+='--fg'}
if ($InlineSkin) {$arguments+='--inline-skin'}
if ($Adaptive) {$arguments+='--adaptive'}
if ($Visible) {$arguments+='--present-test'}
if ($FullDisplay) {$arguments+=@('--display-test','--seconds',$Seconds)}
if ($Sync) {$arguments+='--vsync'}
$game=Start-Process -FilePath $exe -ArgumentList $arguments -WindowStyle Hidden -PassThru
$csv=Join-Path $root "evidence\$Tag-presentmon.csv"
$session="KineticShardMeasure$($game.Id)"
$monitor=Start-Process -FilePath $tool -ArgumentList @('--process_id',$game.Id,'--session_name',$session,'--no_track_input','--track_frame_type','--no_console_stats','--output_file',('"' + $csv + '"'),'--timed',($Seconds+11),'--terminate_after_timed','--terminate_on_proc_exit') -WindowStyle Hidden -RedirectStandardError (Join-Path $root "evidence\$Tag-presentmon.log") -PassThru
$game.WaitForExit()
$monitor.WaitForExit()
Write-Output ("Game {0}, PresentMon {1}" -f $game.ExitCode,$monitor.ExitCode)
if ($game.ExitCode -ne 0 -or $monitor.ExitCode -ne 0 -or !(Test-Path -LiteralPath $csv)) {
    Get-Content -LiteralPath (Join-Path $root "evidence\$Tag-presentmon.log") -Tail 6
    throw 'No complete process-scoped presentation trace. See the run logs.'
}
Get-Content -LiteralPath $csv -TotalCount 3
