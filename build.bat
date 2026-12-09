@echo off
rem Build helper. UTF-8 code page is REQUIRED: the project path contains non-ASCII
rem (Zirnis). CMake writes build.ninja in the console code page; under cp1257 the
rem ninja header-deps tracking breaks and every build becomes a full rebuild.
rem Usage: build.bat [extra cmake --build args, e.g. --target install-fl]
call "C:\Users\eigulys\Documents\AlchemyBridge\tools\MSVC\VC\Auxiliary\Build\vcvars64.bat"
chcp 65001 >nul
"C:\Users\eigulys\Documents\AlchemyBridge\tools\cmake-4.4.5-windows-x86_64\bin\cmake.exe" --build "%~dp0build" %*