@echo off
net session >nul 2>&1
if errorlevel 1 ( echo Ejecuta como ADMINISTRADOR ^(clic derecho - Ejecutar como administrador^). & pause & exit /b 1 )
set "DST=%CommonProgramFiles%\VST3\ShakeBreaker.vst3"
if exist "%DST%" rmdir /s /q "%DST%"
xcopy /E /I /Y "%~dp0ShakeBreaker.vst3" "%DST%" >nul
echo Instalado en %DST%
echo FL Studio: Options ^> Manage plugins ^> Find installed plugins.
pause
