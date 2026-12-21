# Build only. No device enumeration, erasing, writing or network access.
param([switch]$VerifyOnly)
$ErrorActionPreference='Stop'
Set-Location -LiteralPath $PSScriptRoot
. ./arduino-env.ps1
[System.Diagnostics.Process]::GetCurrentProcess().PriorityClass='BelowNormal'

$sketch=(Resolve-Path '../JEPAfishVoice').Path
$model=Join-Path $a 'd/packages/esp32/tools/esp32s3-libs/3.3.6/esp_sr/srmodels.bin'
if (!(Test-Path -LiteralPath $cli) -or !(Test-Path -LiteralPath $model)) { throw 'Run build/bootstrap.ps1 to install pinned tools first' }
if (!(Test-Path -LiteralPath "$sketch/JEPAfishVoice.ino")) { throw 'Missing JEPAfishVoice.ino' }
if (!$VerifyOnly) {
    $root=Split-Path -Parent $PSScriptRoot
    $paths='"-fmacro-prefix-map='+$root+'=."'
    & $cli compile --jobs 2 --fqbn $fqbn --build-path "$a/v" --build-property "compiler.cpp.extra_flags=-fstack-usage $paths" --build-property "compiler.c.extra_flags=$paths" --build-property 'upload.maximum_size=5177344' $sketch
    if ($LASTEXITCODE) { throw 'Voice firmware compile failed' }
}
& python -B voice-merge.py "$a/v" "$model" "$sketch" "$PSScriptRoot/voice-output"
if ($LASTEXITCODE) { throw 'Speech image verification failed' }
Get-ChildItem -Path "$a/v/sketch/*.su" | Select-String -Pattern 'jepa::Engine::(search|go)\(|jf::(begin|think|restoreHash)\(' | ForEach-Object { $_.Line }
