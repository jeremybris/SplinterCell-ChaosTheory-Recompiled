@echo off
rem Builds at low priority, so the PC stays usable: build-lowprio.bat <jobs> [targets...]
setlocal
call "%~dp0env.bat" || exit /b 1
cd /d "%~dp0.."
set "JOBS=%1"
shift
set "T="
:next
if not "%1"=="" set "T=%T% --target %1" & shift & goto next
if not exist out\build\release\build.ninja call tools\configure.bat || exit /b 1
start "" /b /wait /belownormal cmake --build out\build\release -j %JOBS% %T%
if errorlevel 1 exit /b 1
rem as in build.bat: this build's DLLs are the current ones
for %%e in (SplinterCellCT SplinterCellCT_Campaign SplinterCellCT_Versus) do if exist out\build\release\%%e.dll (
    del out\build\release\%%e_built.txt 2>nul
    copy /b out\build\release\%%e.dll+,, out\build\release\%%e.dll >nul
)
exit /b 0
