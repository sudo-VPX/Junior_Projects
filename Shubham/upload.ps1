param(
  [string]$Port = "",
  [string]$Fqbn = "esp32:esp32:esp32"
)

$ErrorActionPreference = "Stop"
$SketchDir = Join-Path $PSScriptRoot "esp32_irrigation"

if (-not (Get-Command arduino-cli -ErrorAction SilentlyContinue)) {
  Write-Host "ERROR: arduino-cli was not found in PATH." -ForegroundColor Red
  exit 1
}

if (-not $Port) {
  $json = arduino-cli board list --format json | ConvertFrom-Json
  $ports = @()
  if ($json.detected_ports) {
    $ports = $json.detected_ports
  }

  $match = $ports | Where-Object {
    $label = "$($_.port.address) $($_.port.protocol_label) $($_.matching_boards.name -join ' ')"
    $label -match "COM\d+" -and ($label -match "CP210|CH340|CH910|FTDI|UART|ESP32|USB")
  } | Select-Object -First 1

  if (-not $match) {
    $match = $ports | Where-Object { $_.port.address -match "^COM\d+$" } | Select-Object -First 1
  }

  if ($match) {
    $Port = $match.port.address
  }
}

Write-Host "Compiling ESP32 firmware ($Fqbn)..." -ForegroundColor Cyan
arduino-cli compile --fqbn $Fqbn "$SketchDir"

if (-not $Port) {
  Write-Host ""
  Write-Host "Compile succeeded, but no ESP32 COM port is currently detected." -ForegroundColor Yellow
  Write-Host "1. Plug your ESP32 into your laptop using a DATA-capable USB cable."
  Write-Host "2. Check Device Manager -> Ports (COM & LPT) for CP210x or CH340."
  Write-Host "3. Re-run .\upload.bat (or pass -Port COMx)."
  exit 2
}

Write-Host "Uploading to ESP32 on $Port..." -ForegroundColor Green
arduino-cli upload -p $Port --fqbn $Fqbn "$SketchDir"
Write-Host ""
Write-Host "Upload complete! Connect to Wi-Fi '_ESP_' (Pass: ESP_123_ab) and open 192.168.4.1" -ForegroundColor Green
