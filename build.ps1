# =============================================================================
# hott-sniffer firmware build script (Raspberry Pi Pico / RP2040)
#
# Usage:
#   .\build.ps1            normal (incremental) build
#   .\build.ps1 -Clean     wipe the build directory first, then full rebuild
#   .\build.ps1 -Flash     after a successful build, copy the UF2 to a mounted
#                          RPI-RP2 drive (Pico must be in BOOTSEL mode)
#
# Reuses the toolchain that ships with the pico-sdk install. Edit the version
# paths below if the pico-sdk install layout changes.
# =============================================================================

param(
    [switch]$Clean,
    [switch]$Flash
)

$ErrorActionPreference = "Stop"

# --- pico-sdk install layout (adjust versions here if needed) ----------------
$PicoRoot   = "$env:USERPROFILE\.pico-sdk"
$SdkVer     = "2.2.0"
$ToolchainV = "15_2_Rel1"
$CMakeVer   = "v3.31.5"
$NinjaVer   = "v1.12.1"
$ToolsVer   = "2.2.0"
$PicotoolV  = "2.2.0-a4"

$SdkPath       = "$PicoRoot\sdk\$SdkVer"
$ToolchainPath = "$PicoRoot\toolchain\$ToolchainV"
$PioasmDir     = "$PicoRoot/tools/$ToolsVer/pioasm"
$PicotoolDir   = "$PicoRoot/picotool/$PicotoolV/picotool"

# --- environment -------------------------------------------------------------
$env:PICO_SDK_PATH       = $SdkPath
$env:PICO_TOOLCHAIN_PATH = $ToolchainPath
$env:Path = "$PicoRoot\cmake\$CMakeVer\bin;" +
            "$PicoRoot\ninja\$NinjaVer;" +
            "$ToolchainPath\bin;" +
            $env:Path

# --- locate the project folder (this script lives in it) ---------------------
$ProjDir  = $PSScriptRoot
$BuildDir = "$ProjDir\build"
Set-Location $ProjDir

# --- sanity checks -----------------------------------------------------------
if (-not (Test-Path $SdkPath)) {
    Write-Host "ERROR: PICO_SDK_PATH not found: $SdkPath" -ForegroundColor Red
    exit 1
}
if (-not (Test-Path "$ToolchainPath\bin\arm-none-eabi-gcc.exe")) {
    Write-Host "ERROR: ARM toolchain not found: $ToolchainPath" -ForegroundColor Red
    exit 1
}

# --- clean -------------------------------------------------------------------
if ($Clean -and (Test-Path $BuildDir)) {
    Write-Host "Cleaning build directory..." -ForegroundColor Cyan
    Remove-Item -Recurse -Force $BuildDir
}

# --- configure (only if needed) ----------------------------------------------
if (-not (Test-Path "$BuildDir\build.ninja")) {
    Write-Host "Configuring CMake..." -ForegroundColor Cyan
    cmake -S . -B build -G Ninja `
        -Dpioasm_DIR="$PioasmDir" `
        -Dpicotool_DIR="$PicotoolDir"
    if ($LASTEXITCODE -ne 0) {
        Write-Host "ERROR: CMake configure failed." -ForegroundColor Red
        exit 1
    }
}

# --- build -------------------------------------------------------------------
Write-Host "Building..." -ForegroundColor Cyan
cmake --build build
if ($LASTEXITCODE -ne 0) {
    Write-Host "ERROR: Build failed." -ForegroundColor Red
    exit 1
}

# --- report ------------------------------------------------------------------
$Uf2 = "$BuildDir\hott-sniffer.uf2"
if (Test-Path $Uf2) {
    $SizeKB = [math]::Round((Get-Item $Uf2).Length / 1KB, 1)
    Write-Host "BUILD OK -> $Uf2 ($SizeKB KB)" -ForegroundColor Green
} else {
    Write-Host "WARNING: build finished but UF2 not found at $Uf2" -ForegroundColor Yellow
    exit 1
}

# --- optional flash ----------------------------------------------------------
if ($Flash) {
    $Drive = Get-Volume | Where-Object { $_.FileSystemLabel -eq "RPI-RP2" }
    if ($Drive) {
        $Dest = "$($Drive.DriveLetter):\"
        Write-Host "Flashing to $Dest ..." -ForegroundColor Cyan
        Copy-Item $Uf2 $Dest
        Write-Host "Flashed. Pico will reboot." -ForegroundColor Green
    } else {
        Write-Host "No RPI-RP2 drive found - hold BOOTSEL while plugging in the Pico." -ForegroundColor Yellow
    }
}
