param(
    [switch]$Clean,
    [string]$WifiSsid = "",
    [string]$WifiPassword = ""
)

$env:PICO_SDK_PATH = "C:/VSARM/sdk/pico/pico-sdk"
# Uncomment if FreeRTOS-Kernel is cloned somewhere other than C:/VSARM/sdk/pico/FreeRTOS-Kernel:
# $env:FREERTOS_KERNEL_PATH = "C:/VSARM/sdk/pico/FreeRTOS-Kernel"

$srcDir   = "$PSScriptRoot/MS_03_Team_49_Code"
$buildDir = "$PSScriptRoot/build"

if ($Clean -and (Test-Path $buildDir)) {
    Write-Host "Cleaning $buildDir..." -ForegroundColor Yellow
    Remove-Item $buildDir -Recurse -Force
}

$needConfigure = -not (Test-Path "$buildDir/build.ninja")

# Auto-reconfigure if FreeRTOS-Kernel was added after the initial non-RTOS configure
if (-not $needConfigure) {
    $hasFreeRtosNow = [bool]$env:FREERTOS_KERNEL_PATH -or (Test-Path "$env:PICO_SDK_PATH/../FreeRTOS-Kernel") -or (Test-Path "$srcDir/FreeRTOS-Kernel/tasks.c")
    $cacheText = Get-Content "$buildDir/CMakeCache.txt" -Raw -ErrorAction SilentlyContinue
    $hadFreeRtosCached = $cacheText -match "FREERTOS_KERNEL_PATH:PATH="
    if ($hasFreeRtosNow -and (-not $hadFreeRtosCached)) {
        Write-Host "Detected newly added FreeRTOS-Kernel; re-configuring CMake..." -ForegroundColor Cyan
        $needConfigure = $true
    }
}

if ($WifiSsid -ne "") {
    $needConfigure = $true
}

if ($needConfigure) {
    Write-Host "Configuring MS_03_Team_49 with CMake..." -ForegroundColor Cyan
    $cmakeArgs = @("-B", $buildDir, "-S", $srcDir, "-GNinja")
    if ($WifiSsid -ne "") {
        $cmakeArgs += "-DWIFI_SSID=$WifiSsid"
        $cmakeArgs += "-DWIFI_PASSWORD=$WifiPassword"
    }
    cmake @cmakeArgs
    if ($LASTEXITCODE -ne 0) {
        Write-Host "CMake configure FAILED!" -ForegroundColor Red
        exit 1
    }
}

Write-Host "Building MS_03_Team_49 firmware..." -ForegroundColor Cyan
cmake --build $buildDir
if ($LASTEXITCODE -eq 0) {
    Write-Host "Build SUCCESS!" -ForegroundColor Green
    Write-Host "Binary ready at: $buildDir/ms_03_team_49.uf2" -ForegroundColor Yellow
} else {
    Write-Host "Build FAILED!" -ForegroundColor Red
    exit 1
}
