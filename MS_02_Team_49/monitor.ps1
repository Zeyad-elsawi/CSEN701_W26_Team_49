Write-Host "Connecting to Raspberry Pi Pico on COM5 (115200 baud)... Press Ctrl+C to exit." -ForegroundColor Cyan

$port = New-Object System.IO.Ports.SerialPort "COM5", 115200, None, 8, one
$port.ReadTimeout = 1000
$port.DtrEnable = $true
$port.RtsEnable = $true

try {
    $port.Open()
    Write-Host "Connected! Live Pico output:" -ForegroundColor Green
    while ($true) {
        try {
            $line = $port.ReadLine()
            Write-Host $line
        } catch [System.TimeoutException] {
            # continue waiting
        }
    }
} catch {
    Write-Host "Error opening COM5: $_" -ForegroundColor Red
} finally {
    if ($port.IsOpen) {
        $port.Close()
    }
}

