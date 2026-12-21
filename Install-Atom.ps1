# JEPAfish by Justin Diamond. Run on Windows with a specific USB COM port.
[CmdletBinding()]
param(
    [Parameter(Mandatory=$true)][ValidatePattern('^COM[1-9][0-9]*$')][string] $Port,
    [string] $EsptoolPath,
    [switch] $BackupOnly
)
$ErrorActionPreference='Stop'
$image = Join-Path $PSScriptRoot 'JEPAfishVoice-8MiB.bin'
$details = Get-Content -Raw -LiteralPath (Join-Path $PSScriptRoot 'verification.json') | ConvertFrom-Json
if ((Get-Item -LiteralPath $image).Length -ne 8388608 -or (Get-FileHash -LiteralPath $image -Algorithm SHA256).Hash -ne $details.image_sha256) {
    throw 'This image did not pass the size and SHA-256 checks. Do not install it.'
}
if (!$EsptoolPath) {
    $tool = Get-Command esptool.exe -ErrorAction SilentlyContinue | Select-Object -First 1
    if ($tool) { $EsptoolPath = $tool.Source }
}
if (!$EsptoolPath) { throw 'Install esptool 5 first or provide its full path using -EsptoolPath.' }
function Invoke-AtomTool {
    param([string[]] $ToolArgs)
    # Keep the application from updating NVS between reading/writing and verification.
    & $EsptoolPath --chip esp32s3 --port $Port --baud 460800 --after no-reset @ToolArgs
    if ($LASTEXITCODE -ne 0) { throw 'esptool failed. Check the port and cable. No further steps will run.' }
}
Write-Host 'For the AtomS3R AI Chatbot Kit V1B only. Disconnect other ESP boards.'
$board = Invoke-AtomTool -ToolArgs @('flash-id')
$board | Write-Output
if (($board -join ' ') -notmatch 'Detected flash size:\s*8\s*MB\b') { throw 'Expected an 8 MB ESP32-S3. No writes attempted.' }
$private = Join-Path $env:LOCALAPPDATA 'JEPAfish\AtomBackups'
New-Item -ItemType Directory -Path $private -Force | Out-Null
$backup = Join-Path $private ("before-JEPAfish-" + [guid]::NewGuid().ToString('N') + ".bin")
Invoke-AtomTool -ToolArgs @('read-flash','0x0','0x800000',$backup)
if ((Get-Item -LiteralPath $backup).Length -ne 8388608) { throw 'Incomplete backup. No writes attempted.' }
Invoke-AtomTool -ToolArgs @('verify-flash','0x0',$backup)
Write-Host "Keep this backup private. It may contain Wi-Fi or account credentials. $backup"
if ($BackupOnly) { Write-Host 'Backup verified. Reset the kit to return to the original app.'; return }
Write-Host "This replaces ALL firmware and stored data on $Port. Leave the same kit attached."
if ((Read-Host "Type INSTALL $Port to proceed") -cne "INSTALL $Port") { Write-Host 'Cancelled after backup. Reset the kit to return to the original app.'; return }
Invoke-AtomTool -ToolArgs @('write-flash','0x0',$image)
Invoke-AtomTool -ToolArgs @('verify-flash','0x0',$image)
Write-Host 'Image verified. Reset the Atom with its microphone base attached.'
