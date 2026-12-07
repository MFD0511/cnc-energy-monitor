$Root = Split-Path -Parent $MyInvocation.MyCommand.Path
$PgBin = Join-Path $Root 'backend\pgsql.local\pgsql\bin'
$PgData = Join-Path $Root 'backend\pgsql.local\data'

foreach ($port in @(5173, 3000, 1883)) {
  $conns = Get-NetTCPConnection -LocalPort $port -State Listen -ErrorAction SilentlyContinue
  foreach ($c in $conns) {
    Stop-Process -Id $c.OwningProcess -Force -ErrorAction SilentlyContinue
  }
}

if (Test-Path (Join-Path $PgData 'postmaster.pid')) {
  & (Join-Path $PgBin 'pg_ctl.exe') -D $PgData stop -m fast | Out-Null
}

Write-Host 'All CNC Energy Monitor IoT services stopped.'
