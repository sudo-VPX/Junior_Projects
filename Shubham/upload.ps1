param(
  [string]$Port = "",
  [string]$Fqbn = ""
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
  if ($json.detected_ports) { $ports = $json.detected_ports }

  $match = $ports | Where-Object {
    $label = "$($_.port.address) $($_.port.protocol_label) $($_.matching_boards.name -join ' ')"
    $label -match "COM\d+" -and ($label -match "CP210|CH340|CH910|FTDI|UART|ESP|USB")
  } | Select-Object -First 1

  if (-not $match) {
    $match = $ports | Where-Object { $_.port.address -match "^COM\d+$" } | Select-Object -First 1
  }
  if ($match) { $Port = $match.port.address }
}

if (-not $Fqbn) {
  $Fqbn = "esp32:esp32:esp32"
  if ($Port -and (Get-Command esptool -ErrorAction SilentlyContinue)) {
    Write-Host "Detecting chip on $Port..." -ForegroundColor Cyan
    $chipOut = & esptool --port $Port chip-id 2>&1 | Out-String
    if ($chipOut -match "Detecting chip type\.\.\.\s*ESP8266") {
      $Fqbn = "esp8266:esp8266:nodemcuv2"
      Write-Host "Detected ESP8266EX -> using FQBN $Fqbn" -ForegroundColor Yellow
    } elseif ($chipOut -match "Detecting chip type\.\.\.\s*ESP32-S3") {
      $Fqbn = "esp32:esp32:esp32s3"
      Write-Host "Detected ESP32-S3 -> using FQBN $Fqbn" -ForegroundColor Green
    } elseif ($chipOut -match "Detecting chip type\.\.\.\s*ESP32-C3") {
      $Fqbn = "esp32:esp32:esp32c3"
      Write-Host "Detected ESP32-C3 -> using FQBN $Fqbn" -ForegroundColor Green
    } elseif ($chipOut -match "Detecting chip type\.\.\.\s*ESP32") {
      $Fqbn = "esp32:esp32:esp32"
      Write-Host "Detected ESP32 -> using FQBN $Fqbn" -ForegroundColor Green
    }
  }
}

Write-Host "Compiling firmware ($Fqbn)..." -ForegroundColor Cyan
arduino-cli compile --fqbn $Fqbn "$SketchDir"

if (-not $Port) {
  Write-Host ""
  Write-Host "Compile succeeded, but no COM port is currently detected." -ForegroundColor Yellow
  exit 2
}

Write-Host "Uploading to $Port ($Fqbn)..." -ForegroundColor Green
arduino-cli upload -p $Port --fqbn $Fqbn "$SketchDir"
Write-Host ""
Write-Host "Upload complete! Connect to Wi-Fi '_ESP_' (Pass: ESP_123_ab) and open 192.168.4.1" -ForegroundColor Green
