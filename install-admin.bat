@echo off
rem Elevated install: run via UAC (Start-Process -Verb RunAs) or from an admin cmd.
call "C:\Users\eigulys\Documents\AlchemyBridge\tools\MSVC\VC\Auxiliary\Build\vcvars64.bat"
rem UTF-8 code page required: project path has non-ASCII (Zirnis); CMake writes
rem build.ninja in the console code page, cp1257 breaks ninja header-deps tracking.
chcp 65001 >nul
"C:\Users\eigulys\Documents\AlchemyBridge\tools\cmake-4.4.5-windows-x86_64\bin\cmake.exe" --build "%~dp0build" --target install-fl
echo.
pause