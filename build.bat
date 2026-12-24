@echo off
rem Build-Helfer: MSVC-Umgebung + cmake configure/build
rem Aufruf: build.bat [debug|release]   (default: debug)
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

rem windeployqt: Qt-DLLs neben die exe + serverquerydocs fuer die
rem Command-Registry mitliefern (findDocsDir findet appDir\serverquerydocs)
if exist "%~dp0build\app\%CFG%\ts6admin.exe" (
  "%QTPREFIX%\bin\windeployqt.exe" --no-translations "%~dp0build\app\%CFG%\ts6admin.exe" >nul
  if not exist "%~dp0build\app\%CFG%\serverquerydocs" (
    xcopy /E /I /Y /Q "%~dp0resources\serverquerydocs" "%~dp0build\app\%CFG%\serverquerydocs" >nul
  )
  rem .qm-Dateien (i18n) liegen durch qt_add_translations bereits neben der exe
  rem MSVC-CRT privat beilegen — Rechner ohne vcredist-2015+ kriegen sonst
  rem "vcruntime140.dll nicht gefunden". VCToolsRedistDir kommt aus vcvars64.
  rem Das .iss packt alle {SRC}\*.dll automatisch mit.
  for /d %%D in ("%VCToolsRedistDir%x64\Microsoft.VC*.CRT") do (
    xcopy /Y /Q "%%D\*.dll" "%~dp0build\app\%CFG%\" >nul
  )
)
echo === %CFG% fertig: %~dp0build\app\%CFG%\ts6admin.exe ===
