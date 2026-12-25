@echo off
REM ============================================================
REM  Ejecuta las pruebas automaticas del profesor, de sus herramientas y del planificador (no necesitan
REM  ninguna IA conectada: se simula). Uso: doble clic o "probar.bat".
REM ============================================================
cd /d "%~dp0"
set "PY=%UNIVERSALIS_PYTHON%"
if not defined PY if exist "%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe" set "PY=%USERPROFILE%\.cache\codex-runtimes\codex-primary-runtime\dependencies\python\python.exe"
if not defined PY set "PY=python"
set PYTHONIOENCODING=utf-8
set PYTHONDONTWRITEBYTECODE=1
"%PY%" profesor\pruebas\test_profesor.py
if errorlevel 1 (echo. & echo  Hay pruebas que fallan. & pause & exit /b 1)
"%PY%" profesor\pruebas\test_estudio.py
if errorlevel 1 (echo. & echo  Hay pruebas que fallan. & pause & exit /b 1)
"%PY%" profesor\pruebas\test_herramientas.py
if errorlevel 1 (echo. & echo  Hay pruebas que fallan. & pause & exit /b 1)
"%PY%" profesor\pruebas\test_temas.py
if errorlevel 1 (echo. & echo  Hay pruebas que fallan. & pause & exit /b 1)
"%PY%" profesor\pruebas\test_conexion_ia.py
if errorlevel 1 (echo. & echo  Hay pruebas que fallan. & pause & exit /b 1)
REM Pruebas en C++ (planificador, deshacer, musica, expediente y calendarios): las compila compilar.bat
set "O=%LOCALAPPDATA%\LIS\Universalis\obj"
if not exist "%O%\test_plan.exe" set "O=obj"
for %%P in (plan historial musica curso) do (
    if exist "%O%\test_%%P.exe" (
        "%O%\test_%%P.exe"
        if errorlevel 1 (echo. & echo  Hay pruebas que fallan: %%P. & pause & exit /b 1)
    ) else echo  [sin pasar] test_%%P: ejecuta antes compilar.bat
)
echo. & echo  Todas las pruebas pasan.
if /i not "%~1"=="auto" pause
