param(
    [string]$Port = 'COM4',
    [int]$Baud = 921600,
    [switch]$SkipBackup,
    [string]$BuildDir = "$PSScriptRoot\build-game"
)
$ErrorActionPreference = 'Stop'
$root = $PSScriptRoot
$python = "$root\.tools\python55\Scripts\python.exe"
$appBin = "$BuildDir\phone_s3_words_demo.bin"
$tableBin = "$BuildDir\partition_table\partition-table.bin"
$backupDir = "$root\.device-backups\$(Get-Date -Format 'yyyy-MM-dd')"

# esptool ships unpacked in .tools/esptool56; put it on the module path so the
# quoting of a -c one-liner can never mangle the import.
if ($env:PYTHONPATH) { $env:PYTHONPATH = "$root\.tools\esptool56;" + $env:PYTHONPATH }
else { $env:PYTHONPATH = "$root\.tools\esptool56" }

function Invoke-Esptool {
    param([Parameter(ValueFromRemainingArguments = $true)][string[]]$Arguments)
    & $python -m esptool @Arguments
    if ($LASTEXITCODE -ne 0) { throw "esptool failed (exit $LASTEXITCODE)" }
}

if (-not (Test-Path $appBin)) { throw "Missing firmware: $appBin. Run build-game.ps1 first." }
if (-not (Test-Path $tableBin)) { throw "Missing partition table: $tableBin" }

$appSize = (Get-Item $appBin).Length
if ($appSize -gt 6MB) { throw "Firmware is $appSize bytes, larger than the 6 MB factory partition." }

Write-Host "Device : $Port"
Write-Host "Firmware: $appBin ($appSize bytes)"
Write-Host "Table   : $tableBin"
Write-Host ""

# 1. Identify the chip and confirm flash size before touching anything.
Invoke-Esptool --chip esp32s3 --port $Port flash-id

if (-not $SkipBackup) {
    New-Item -ItemType Directory -Force -Path $backupDir | Out-Null
    $tableBackup = Join-Path $backupDir 'partition-table-before-words.bin'
    if (-not (Test-Path $tableBackup)) {
        Write-Host "Backing up partition table sector (0x8000, 4 KB)..."
        Invoke-Esptool --chip esp32s3 --port $Port --baud $Baud --before default-reset --after no-reset `
            read-flash 0x8000 0x1000 $tableBackup
        Write-Host ("SHA256: " + (Get-FileHash $tableBackup -Algorithm SHA256).Hash)
    }
    $appBackup = Join-Path $backupDir 'app-partition-before-words.bin'
    if (-not (Test-Path $appBackup)) {
        Write-Host "Backing up the 6 MB application area (0x20000)... this takes about two minutes."
        Invoke-Esptool --chip esp32s3 --port $Port --baud $Baud --before default-reset --after no-reset `
            read-flash 0x20000 0x600000 $appBackup
        Write-Host ("SHA256: " + (Get-FileHash $appBackup -Algorithm SHA256).Hash)
    }
    Write-Host "Backups in $backupDir"
}

# 2. Partition table first: the app partition grows to 6 MB and a 1 MB worddata
#    partition is added for downloaded word books.
Write-Host ""
Write-Host "Writing partition table at 0x8000..."
Invoke-Esptool --chip esp32s3 --port $Port --baud $Baud --before default-reset --after no-reset `
    write-flash --no-progress --flash-mode keep --flash-size keep --flash-freq keep 0x8000 $tableBin

# 3. Application image. Only the app partition is touched; NVS and the
#    bootloader stay as they are, so saved progress survives re-flashing.
Write-Host "Writing application at 0x20000..."
Invoke-Esptool --chip esp32s3 --port $Port --baud $Baud --before default-reset --after hard-reset `
    write-flash --no-progress --flash-mode keep --flash-size keep --flash-freq keep 0x20000 $appBin

Write-Host ""
Write-Host "Done. Watch the serial log for 'Project name: phone_s3_words_demo' and 'Install app: Words'."
Write-Host "If the desktop does not show the Words icon, press the reset button once."
