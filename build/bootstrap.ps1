$ErrorActionPreference = 'Stop'
. "$PSScriptRoot/arduino-env.ps1"
if (!(Test-Path -LiteralPath $cli)) {
    $archive = Join-Path $a 'arduino.zip'
    Invoke-WebRequest -Uri 'https://github.com/arduino/arduino-cli/releases/download/v1.6.1/arduino-cli_1.6.1_Windows_64bit.zip' -OutFile $archive
    if ((Get-FileHash $archive -Algorithm SHA256).Hash -ne 'af2575009a30a0e7963985322857c8ec2439f8ed026c06f293219ee314f99d87') { throw 'Arduino CLI archive hash mismatch' }
    Expand-Archive -LiteralPath $archive -DestinationPath $a
}
& $cli version
& $cli core update-index
& $cli core install 'esp32:esp32@3.3.6' --skip-post-install
if ($LASTEXITCODE) { throw 'ESP32 tools installation failed' }
& $cli lib install 'M5GFX@0.3.1'
if ($LASTEXITCODE) { throw 'M5GFX installation failed' }
& $cli lib install 'M5Unified@0.3.1' --no-deps
if ($LASTEXITCODE) { throw 'M5Unified installation failed' }
& $cli board details --fqbn $fqbn
