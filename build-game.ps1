param(
    [string]$IdfPath = "$PSScriptRoot\.tools\esp-idf-v5.5.5",
    [string]$PythonPath = "$PSScriptRoot\.tools\python55\Scripts\python.exe",
    [string]$ToolsPath = 'C:\Espressif\tools',
    [int]$Jobs = 3,
    [switch]$ProvisionSd
)
$ErrorActionPreference = 'Stop'
# This script only builds. It deliberately has no flash/erase/serial actions.
$env:IDF_PATH = (Resolve-Path -LiteralPath $IdfPath).Path
$env:IDF_TOOLS_PATH = "$PSScriptRoot\.tools"
$env:IDF_PYTHON_ENV_PATH = Split-Path (Split-Path $PythonPath)
$env:IDF_PYTHON_CHECK_CONSTRAINTS = 'yes'
$env:ESP_IDF_VERSION = '5.5'
if (Test-Path -LiteralPath "$ToolsPath\esp-rom-elfs\20241011") {
    $env:ESP_ROM_ELF_DIR = "$ToolsPath\esp-rom-elfs\20241011"
}
$env:IDF_COMPONENT_CACHE_PATH = "$PSScriptRoot\.component-cache"
$env:PYTHONUNBUFFERED = '1'
# Unbounded parallelism (ninja defaults to one job per core) thrashes this
# machine: the two 2.4 MB generated font sources and the 36 MB link step need
# a lot of RAM, jobs start waiting on each other and the build looks hung.
$env:IDF_PY_BUILD_JOBS = "$Jobs"
$env:PATH = "$(Split-Path $PythonPath);$ToolsPath\cmake\3.30.2\bin;$PSScriptRoot\.tools\ninja-arm64;$ToolsPath\xtensa-esp-elf\esp-14.2.0_20260121\xtensa-esp-elf\bin;$ToolsPath\esp32ulp-elf\2.38_20240113\esp32ulp-elf\bin;$env:PATH"
$provisionFlag = if ($ProvisionSd) { 'ON' } else { 'OFF' }
& $PythonPath "$env:IDF_PATH\tools\idf.py" -C "$PSScriptRoot\examples\esp-idf\03_esp-brookesia" -B "$PSScriptRoot\build-game" -D "CMAKE_MAKE_PROGRAM=$PSScriptRoot/.tools/ninja-arm64/ninja.exe" -D "DEVICE_PROVISIONING=$provisionFlag" build
if ($LASTEXITCODE -ne 0) { throw "Game build failed with exit code $LASTEXITCODE" }
