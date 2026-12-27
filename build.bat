@echo off
rem Build helper: MSVC environment + cmake configure/build
rem Usage: build.bat [debug|release]   (default: debug)
set "CMAKE=C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
set "QTPREFIX=C:\Qt\6.8.3\msvc2022_64"

set "CFG=Debug"
if /i "%~1"=="release" set "CFG=Release"
if /i "%~1"=="debug"   set "CFG=Debug"

call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if not exist "%~dp0build\CMakeCache.txt" (
  "%CMAKE%" -S "%~dp0." -B "%~dp0build" -DCMAKE_PREFIX_PATH="%QTPREFIX%" || exit /b %errorlevel%
)
"%CMAKE%" --build "%~dp0build" --config %CFG% || exit /b %errorlevel%

rem windeployqt: Qt DLLs next to the exe + ship serverquerydocs for the
rem command registry (findDocsDir looks for appDir\serverquerydocs)
if exist "%~dp0build\app\%CFG%\ts6admin.exe" (
  "%QTPREFIX%\bin\windeployqt.exe" --no-translations "%~dp0build\app\%CFG%\ts6admin.exe" >nul
  if not exist "%~dp0build\app\%CFG%\serverquerydocs" (
    xcopy /E /I /Y /Q "%~dp0resources\serverquerydocs" "%~dp0build\app\%CFG%\serverquerydocs" >nul
  )
  rem .qm files (i18n) already sit next to the exe via qt_add_translations
  rem Bundle MSVC CRT privately — machines without vcredist-2015+ would
  rem otherwise get "vcruntime140.dll not found". VCToolsRedistDir comes from vcvars64.
  rem The .iss automatically packs all {SRC}\*.dll.
  for /d %%D in ("%VCToolsRedistDir%x64\Microsoft.VC*.CRT") do (
    xcopy /Y /Q "%%D\*.dll" "%~dp0build\app\%CFG%\" >nul
  )
)
echo === %CFG% fertig: %~dp0build\app\%CFG%\ts6admin.exe ===
