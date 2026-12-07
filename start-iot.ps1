$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
$PgBin = Join-Path $Root 'backend\pgsql.local\pgsql\bin'
$PgData = Join-Path $Root 'backend\pgsql.local\data'
$PgLog = Join-Path $Root 'backend\pgsql.local\postgres.log'

function Test-Port($Port) {
  $conn = Get-NetTCPConnection -LocalPort $Port -State Listen -ErrorAction SilentlyContinue
  return $null -ne $conn
}

if (-not (Test-Port 5432)) {
  Write-Host 'Starting PostgreSQL...'
  & (Join-Path $PgBin 'pg_ctl.exe') -D $PgData -l $PgLog start | Out-Null
} else {
  Write-Host 'PostgreSQL already running on port 5432'
}

if (-not (Test-Port 1883)) {
  Write-Host 'Starting MQTT Broker (port 1883)...'
  Start-Process -FilePath 'node' -ArgumentList 'src/mqtt/broker.js' -WorkingDirectory (Join-Path $Root 'backend') -WindowStyle Minimized
  Start-Sleep -Seconds 1
} else {
  Write-Host 'MQTT Broker already running on port 1883'
}

if (-not (Test-Port 3000)) {
  Write-Host 'Starting Backend API (port 3000)...'
  Start-Process -FilePath 'node' -ArgumentList 'src/index.js' -WorkingDirectory (Join-Path $Root 'backend') -WindowStyle Minimized
  Start-Sleep -Seconds 2
} else {
  Write-Host 'Backend API already running on port 3000'
}

if (-not (Test-Port 5173)) {
  Write-Host 'Starting Frontend Vite (port 5173)...'
  Start-Process -FilePath 'npm.cmd' -ArgumentList 'run', 'dev' -WorkingDirectory $Root -WindowStyle Minimized
} else {
  Write-Host 'Frontend already running on port 5173'
}

Write-Host ''
Write-Host 'CNC Energy Monitor (IoT Mode) is ready:'
Write-Host '  Frontend: http://localhost:5173'
Write-Host '  Backend:  http://localhost:3000/health'
Write-Host '  MQTT:     0.0.0.0:1883'
