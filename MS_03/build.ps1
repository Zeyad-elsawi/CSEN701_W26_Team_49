$env:PICO_SDK_PATH = "C:/VSARM/sdk/pico/pico-sdk"
# Uncomment once FreeRTOS-Kernel is cloned next to pico-sdk:
# $env:FREERTOS_KERNEL_PATH = "C:/VSARM/sdk/pico/FreeRTOS-Kernel"

$srcDir   = "c:/Users/Zeyad Elsawi/Desktop/Embedded/MS_03/MS_03_Team_49_Code"
$buildDir = "c:/Users/Zeyad Elsawi/Desktop/Embedded/MS_03/build"

if (-not (Test-Path "$buildDir/build.ninja")) {
    Write-Host "Configuring MS_03_Team_49 with CMake..." -ForegroundColor Cyan
    cmake -B $buildDir -S $srcDir -GNinja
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
}
