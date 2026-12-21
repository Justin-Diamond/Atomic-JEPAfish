$a = Join-Path $PSScriptRoot '.build'
$env:ARDUINO_DIRECTORIES_DATA = Join-Path $a 'd'
$env:ARDUINO_DIRECTORIES_DOWNLOADS = Join-Path $a 'cache'
$env:ARDUINO_DIRECTORIES_USER = Join-Path $a 'u'
$env:ARDUINO_BUILD_CACHE_PATH = Join-Path $a 'c'
$env:ARDUINO_BOARD_MANAGER_ADDITIONAL_URLS = 'https://espressif.github.io/arduino-esp32/package_esp32_index.json'
$env:ARDUINO_NETWORK_CONNECTION_TIMEOUT = '300s'
$env:ARDUINO_METRICS_ENABLED = 'false'
$env:TEMP = Join-Path $a 'tmp'
$env:TMP = $env:TEMP
$cli = Join-Path $a 'arduino-cli.exe'
$fqbn = 'esp32:esp32:esp32s3:PSRAM=opi,FlashSize=8M,PartitionScheme=default_8MB,CDCOnBoot=cdc,USBMode=hwcdc'
foreach ($dir in @($env:TEMP, $env:ARDUINO_DIRECTORIES_DATA, $env:ARDUINO_DIRECTORIES_DOWNLOADS, $env:ARDUINO_DIRECTORIES_USER, $env:ARDUINO_BUILD_CACHE_PATH)) {
    New-Item -ItemType Directory -Force -Path $dir | Out-Null
}
