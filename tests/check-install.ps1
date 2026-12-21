# Test the packaged installer without any USB devices, drivers or real esptool.
$ErrorActionPreference='Stop'
$root=(Resolve-Path -LiteralPath (Join-Path $PSScriptRoot '..')).Path
$work=Join-Path $root ('install-check-' + [guid]::NewGuid().ToString('N'))
New-Item -ItemType Directory -Path $work | Out-Null
$prev=$env:LOCALAPPDATA
$env:LOCALAPPDATA=$work
try {
    $source=Join-Path $root 'dist/Atomic-JEPAfish-V1B.zip'
    $wanted='Install-Atom.ps1','verification.json','JEPAfishVoice-8MiB.bin'
    Add-Type -AssemblyName System.IO.Compression.FileSystem
    $zip=[IO.Compression.ZipFile]::OpenRead($source)
    try {
        foreach($name in $wanted) {
            [IO.Compression.ZipFileExtensions]::ExtractToFile($zip.GetEntry($name),(Join-Path $work $name))
        }
    } finally { $zip.Dispose() }
    $mock=Join-Path $work 'esptool-fake.ps1'
    @'
if(($args[0..7] -join " ") -ne '--chip esp32s3 --port COM9999 --baud 460800 --after no-reset'){throw 'Wrong options'}
$action=$args[8]
$script:unused=$events.Add($action)
$global:LASTEXITCODE=0
switch($action){
    'flash-id' { if($scenario -eq 'size'){'Detected flash size: 16MB'}else{'Detected flash size: 8MB'} }
    'read-flash' {
        if($args[9] -ne '0x0' -or $args[10] -ne '0x800000' -or !$args[-1].StartsWith($work)){throw 'Invalid backup'}
        $file=[IO.File]::Create($args[-1])
        try{if ($scenario -ne 'short') {$file.SetLength(8388608)}}finally{$file.Dispose()}
    }
    'verify-flash' { if($scenario -eq 'verify'){$global:LASTEXITCODE=1} }
    'write-flash' {
        if($scenario -ne 'allow' -or $args[9] -ne '0x0' -or $args[-1] -ne (Join-Path $work 'JEPAfishVoice-8MiB.bin')){throw 'Unexpected write'}
    }
    default {throw 'Unknown step'}
}
'@ | Set-Content -LiteralPath $mock
    function Read-Host([string]$Prompt) { if($scenario -eq 'allow'){'INSTALL COM9999'}else{'NO'} }
    foreach($scenario in 'size','short','verify','backup','decline','allow','hash'){
        $events=[Collections.Generic.List[string]]::new()
        $thrown=$false
        if($scenario -eq 'hash'){[IO.File]::WriteAllText((Join-Path $work 'JEPAfishVoice-8MiB.bin'),'bad image')}
        try {
            & (Join-Path $work 'Install-Atom.ps1') -Port COM9999 -EsptoolPath $mock -BackupOnly:($scenario -eq 'backup') *> $null
        } catch { $thrown=$true; $msg=$_.Exception.Message }
        $expected=switch($scenario){
          'hash'{''}
          'size'{'flash-id'}
          'short'{'flash-id read-flash'}
          'allow'{'flash-id read-flash verify-flash write-flash verify-flash'}
          default{'flash-id read-flash verify-flash'}
        }
        if (($events -join ' ') -ne $expected -or $thrown -ne ($scenario -in 'size','short','verify','hash')){
            throw "Failed $scenario. Got $events. $msg"
        }
        Write-Host "PASS $scenario"
    }
} finally {
    $env:LOCALAPPDATA=$prev
    $where=(Resolve-Path -LiteralPath $work).Path
    if((Split-Path -Parent $where) -eq $root -and (Split-Path -Leaf $where) -match '^install-check-[0-9a-f]{32}$'){
        Remove-Item -LiteralPath $where -Recurse -Force
    }
}
