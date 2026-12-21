@echo off
rem Build-Helfer: MSVC-Umgebung + cmake configure/build
set "CMAKE=C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
set "QTPREFIX=C:\Qt\6.8.3\msvc2022_64"
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if not exist "%~dp0build\CMakeCache.txt" (
  "%CMAKE%" -S "%~dp0." -B "%~dp0build" -DCMAKE_PREFIX_PATH="%QTPREFIX%" || exit /b %errorlevel%
)
"%CMAKE%" --build "%~dp0build" %* || exit /b %errorlevel%

rem windeployqt: Qt-DLLs neben die exe + serverquerydocs fuer die
rem Command-Registry mitliefern (findDocsDir findet appDir\serverquerydocs)
if exist "%~dp0build\app\Debug\ts6admin.exe" (
  "%QTPREFIX%\bin\windeployqt.exe" --no-translations "%~dp0build\app\Debug\ts6admin.exe" >nul
  if not exist "%~dp0build\app\Debug\serverquerydocs" (
    xcopy /E /I /Y /Q "%~dp0dev\server\serverquerydocs" "%~dp0build\app\Debug\serverquerydocs" >nul
  )
)
