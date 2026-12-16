param(
  [string]$Port = "",
  [string]$Fqbn = "arduino:avr:uno"
)

$ErrorActionPreference = "Stop"
$SketchDir = Join-Path $PSScriptRoot "arduino_irrigation"

if (-not (Get-Command arduino-cli -ErrorAction SilentlyContinue)) {
  Write-Host "ERROR: arduino-cli was not found in PATH." -ForegroundColor Red
  exit 1
}

if (-not $Port) {
  $json = arduino-cli board list --format json | ConvertFrom-Json
  $ports = @()
  if ($json.detected_ports) { $ports = $json.detected_ports }

  $match = $ports | Where-Object {
    $_.matching_boards -and ($_.matching_boards.fqbn -join ' ') -match "arduino:avr"
  } | Select-Object -First 1

  if (-not $match) {
    $match = $ports | Where-Object {
      $label = "$($_.port.address) $($_.port.protocol_label) $($_.matching_boards.name -join ' ')"
      $label -match "COM\d+" -and ($label -match "Arduino|FTDI|CH340|CP210|USB")
    } | Select-Object -First 1
  }

  if (-not $match) {
    $match = $ports | Where-Object { $_.port.address -match "^COM\d+$" } | Select-Object -First 1
  }

  if ($match) {
    $Port = $match.port.address
    if ($match.matching_boards -and $match.matching_boards[0].fqbn) {
      $Fqbn = $match.matching_boards[0].fqbn
    }
  }
}

Write-Host "Compiling Arduino firmware ($Fqbn)..." -ForegroundColor Cyan
arduino-cli compile --fqbn $Fqbn "$SketchDir"

if (-not $Port) {
  Write-Host ""
  Write-Host "Compile succeeded, but no COM port is currently detected." -ForegroundColor Yellow
  exit 2
}

Write-Host "Uploading to $Port ($Fqbn)..." -ForegroundColor Green
arduino-cli upload -p $Port --fqbn $Fqbn "$SketchDir"
Write-Host ""
Write-Host "Upload complete! Open Serial Monitor on $Port at 9600 baud." -ForegroundColor Green
