@echo off
rem Ejecuta un comando dentro del entorno de MSVC x64 (VS Build Tools 2022).
rem Uso: tools\msvc.cmd <comando> [args...]
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
%*
