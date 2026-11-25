param(
    [string]$PortName = "COM5",
    [int]$BaudRate = 115200
)

Write-Host "Connecting to Raspberry Pi Pico on $PortName ($BaudRate baud)... Press Ctrl+C to exit." -ForegroundColor Cyan

$port = New-Object System.IO.Ports.SerialPort $PortName, $BaudRate, None, 8, one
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
    $available = [System.IO.Ports.SerialPort]::GetPortNames() -join ", "
    if (-not $available) { $available = "(none detected)" }
    Write-Host "Error opening ${PortName}: $_" -ForegroundColor Red
    Write-Host "Available COM ports: $available  (Run: .\monitor.ps1 -PortName COMx)" -ForegroundColor Yellow
} finally {
    if ($port.IsOpen) {
        $port.Close()
    }
}
