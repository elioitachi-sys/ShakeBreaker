@echo off
setlocal
echo === ShakeBreaker - compilar e instalar VST3 para FL Studio ===
net session >nul 2>&1
if errorlevel 1 (
  echo Ejecuta este archivo como ADMINISTRADOR ^(clic derecho - Ejecutar como administrador^).
  pause & exit /b 1
)
where cmake >nul 2>&1
if errorlevel 1 (
  echo Falta CMake. Instala: winget install Kitware.CMake
  pause & exit /b 1
)
cmake -S . -B build -A x64
if errorlevel 1 ( echo Error al configurar. Necesitas Visual Studio con "Desarrollo para escritorio con C++". & pause & exit /b 1 )
cmake --build build --config Release --target ShakeBreaker_VST3
if errorlevel 1 ( echo Error al compilar. & pause & exit /b 1 )
set "SRC=build\ShakeBreaker_artefacts\Release\VST3\ShakeBreaker.vst3"
set "DST=%CommonProgramFiles%\VST3\ShakeBreaker.vst3"
if exist "%DST%" rmdir /s /q "%DST%"
xcopy /E /I /Y "%SRC%" "%DST%" >nul
echo.
echo Instalado en: %DST%
echo En FL Studio: Options ^> Manage plugins ^> Find installed plugins ^(Verify plugins^), busca "ShakeBreaker".
pause
