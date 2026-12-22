@echo off
setlocal EnableExtensions
title Linh Thu - Dau Truong Server
chcp 65001 >nul 2>&1

set "ROOT=%~dp0"
set "SERVER_DIR=%ROOT%server"
set "PORT=8080"
set "URL=http://localhost:%PORT%"

echo ====================================================
echo   LINH THU - KHOI DONG DAU TRUONG (1 CLICK)
echo ====================================================
echo.

where node >nul 2>&1
if errorlevel 1 (
  echo [LOI] Chua cai Node.js tren may nay!
  echo Tai Node.js LTS tai: https://nodejs.org
  echo.
  pause
  exit /b 1
)

if not exist "%SERVER_DIR%\index.js" (
  echo [LOI] Khong tim thay "%SERVER_DIR%\index.js"
  echo Hay de file nay o goc thu muc firmware\
  echo.
  pause
  exit /b 1
)

if not exist "%SERVER_DIR%\node_modules\ws" (
  echo [1/2] Dang cai dat thu vien server (lan dau)...
  pushd "%SERVER_DIR%"
  call npm install --no-audit --no-fund
  if errorlevel 1 (
    echo [LOI] Khong the cai thu vien npm. Kiem tra mang Internet.
    popd
    pause
    exit /b 1
  )
  popd
  echo.
)

REM Neu server da chay san tren cong 8080 thi mo thang trinh duyet
powershell -NoProfile -Command "try { $r = Invoke-WebRequest -UseBasicParsing -TimeoutSec 2 '%URL%/api/health'; if ($r.StatusCode -eq 200) { exit 0 } else { exit 1 } } catch { exit 1 }" >nul 2>&1
if not errorlevel 1 (
  echo [OK] Server da dang chay san! Dang mo trinh duyet...
  start "" "%URL%"
  timeout /t 2 >nul
  exit /b 0
)

echo [2/2] Dang khoi dong server va mo trinh duyet...
start "" /b powershell -NoProfile -WindowStyle Hidden -Command "for($i=0;$i -lt 30;$i++){Start-Sleep -Milliseconds 300; try{$r=Invoke-WebRequest -UseBasicParsing -TimeoutSec 1 '%URL%/api/health'; if($r.StatusCode -eq 200){Start-Process '%URL%'; break}}catch{}}"

pushd "%SERVER_DIR%"
node index.js %PORT%
set "RC=%errorlevel%"
popd

echo.
if not "%RC%"=="0" (
  echo [THONG BAO] Server da dung (ma loi: %RC%).
  pause
)
endlocal
