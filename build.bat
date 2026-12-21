@echo off
rem Build-Helfer: MSVC-Umgebung + cmake configure/build
set "CMAKE=C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
set "QTPREFIX=C:\Qt\6.8.3\msvc2022_64"
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
if not exist "%~dp0build\CMakeCache.txt" (
  "%CMAKE%" -S "%~dp0." -B "%~dp0build" -DCMAKE_PREFIX_PATH="%QTPREFIX%" || exit /b %errorlevel%
)
"%CMAKE%" --build "%~dp0build" %*
