@echo off
rem First set-up only: writes config\<name>.toml for the three programs. It replaces files completed by hand.
setlocal
call "%~dp0env.bat" || exit /b 1
cd /d "%~dp0.."
call tools\configure.bat || exit /b 1
cmake --build out\build\release --target xbe_symbols xbe_recomp -j 6 || exit /b 1
