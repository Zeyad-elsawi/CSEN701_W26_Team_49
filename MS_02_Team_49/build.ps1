$env:PICO_SDK_PATH = "C:/VSARM/sdk/pico/pico-sdk"
Write-Host "Building MS_02_Team_49 firmware..." -ForegroundColor Cyan
cmake --build "c:/Users/Zeyad Elsawi/Desktop/Embedded/MS_02_Team_49/build"
if ($LASTEXITCODE -eq 0) {
    Write-Host "Build SUCCESS!" -ForegroundColor Green
    Write-Host "Binary ready at: C:\Users\Zeyad Elsawi\Desktop\Embedded\MS_02_Team_49\build\ms_02_team_49.uf2" -ForegroundColor Yellow
} else {
    Write-Host "Build FAILED!" -ForegroundColor Red
}

