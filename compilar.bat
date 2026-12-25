@echo off
REM ============================================================
REM  Compila Universalis: gestor_gui.exe (la ventana) y
REM  gestor_asignaturas.exe (los menus de texto), y sus pruebas.
REM  Busca MinGW en el PATH y, si no, en las carpetas habituales
REM  (incluido el que trae Code::Blocks).
REM  Uso:  compilar.bat        -> se para al final para que leas
REM        compilar.bat auto   -> sin pausa (lo usa el lanzador)
REM ============================================================
cd /d "%~dp0"
echo Compilando Universalis. La primera vez tarda unos minutos...
echo.

set "HAY="
where g++ >nul 2>nul && where mingw32-make >nul 2>nul && set "HAY=1"
if not defined HAY (
    for %%D in (
        "%USERPROFILE%\Downloads\CodeBlocks\MinGW\bin"
        "C:\Program Files\CodeBlocks\MinGW\bin"
        "C:\Program Files (x86)\CodeBlocks\MinGW\bin"
        "C:\CodeBlocks\MinGW\bin"
        "C:\msys64\ucrt64\bin"
        "C:\msys64\mingw64\bin"
        "C:\mingw64\bin"
        "C:\MinGW\bin"
    ) do (
        if not defined HAY if exist "%%~D\mingw32-make.exe" (
            set "HAY=1"
            set "SITIO=%%~D"
        )
    )
)
if not defined HAY (
    echo [ERROR] No encuentro MinGW. Instala Code::Blocks con MinGW y vuelve a probar.
    if /i not "%~1"=="auto" pause
    exit /b 1
)
if defined SITIO set "PATH=%SITIO%;%PATH%"

REM Los archivos intermedios van fuera de OneDrive, salvo que la ruta tenga espacios
set "O=%LOCALAPPDATA:\=/%/LIS/Universalis/obj"
if not "%O: =%"=="%O%" set "O=obj"
if not exist "%O:/=\%" mkdir "%O:/=\%"

mingw32-make "O=%O%" -j%NUMBER_OF_PROCESSORS%
if errorlevel 1 (
    echo.
    echo [ERROR] No se ha podido compilar. Si Universalis esta abierto, cierralo y repite.
    if /i not "%~1"=="auto" pause
    exit /b 1
)
mingw32-make "O=%O%" -j%NUMBER_OF_PROCESSORS% consola pruebas-exe
if errorlevel 1 (
    echo.
    echo [AVISO] La ventana esta lista, pero la version de texto o las pruebas no han compilado.
    if /i not "%~1"=="auto" pause
    exit /b 0
)
echo.
echo [OK] gestor_gui.exe y gestor_asignaturas.exe
if /i not "%~1"=="auto" pause
