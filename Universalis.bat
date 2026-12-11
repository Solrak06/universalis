@echo off
REM ============================================================
REM  Universalis (version JavaScript / Electron).
REM  Doble clic para abrirla. Usa los mismos datos que la version
REM  anterior (carpeta datos\), asi que no se pierde nada.
REM  Si falta Electron, lo instala una vez con npm (hace falta Node.js).
REM ============================================================

title Universalis
cd /d "%~dp0"

set "ELECTRON=%~dp0app\node_modules\electron\dist\electron.exe"
if exist "%ELECTRON%" goto abrir

echo.
echo  Falta instalar Electron (solo la primera vez). Instalando...
echo.
where npm >nul 2>nul
if errorlevel 1 (
    echo  No encuentro npm. Instala Node.js desde https://nodejs.org y vuelve a abrir este archivo.
    echo  Mientras tanto puedes usar la version anterior con "Gestor clasico.bat".
    pause
    exit /b 1
)
pushd "%~dp0app"
call npm install
popd
if not exist "%ELECTRON%" (
    echo.
    echo  No se ha podido instalar. Lee los mensajes de arriba.
    pause
    exit /b 1
)

:abrir
start "" "%ELECTRON%" "%~dp0app"
exit /b 0
