param(
    [switch]$Clean,
    [string]$WifiSsid = "",
    [string]$WifiPassword = ""
)

$ErrorActionPreference = "Stop"

$env:PICO_SDK_PATH = "C:/VSARM/sdk/pico/pico-sdk"
$env:PATH = "C:\Program Files\CMake\bin;C:\VSARM\armcc\bin;C:\VSARM\mingw\mingw32\bin;C:\Program Files\Ninja;$env:PATH"

$BuildDir = Join-Path $PSScriptRoot "build"

if ($Clean -and (Test-Path $BuildDir)) {
    Remove-Item -Recurse -Force $BuildDir
}

$needConfig = -not (Test-Path (Join-Path $BuildDir "build.ninja")) -or ($WifiSsid -ne "")
if ($needConfig) {
    Write-Host "Configuring CMake for Evaluation (pico2_w + Wi-Fi TCP)..." -ForegroundColor Cyan
    $cmakeArgs = @("-G", "Ninja", "-S", $PSScriptRoot, "-B", $BuildDir)
    if ($WifiSsid -ne "") {
        $cmakeArgs += "-DWIFI_SSID=$WifiSsid"
        $cmakeArgs += "-DWIFI_PASSWORD=$WifiPassword"
    }
    cmake @cmakeArgs
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

Write-Host "Building evaluation_team_49 firmware..." -ForegroundColor Cyan
ninja -C $BuildDir
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

Write-Host "`nBuild SUCCESS!" -ForegroundColor Green
Write-Host "Flash this UF2 to your Pico 2 W: $BuildDir\evaluation_team_49.uf2" -ForegroundColor Yellow
