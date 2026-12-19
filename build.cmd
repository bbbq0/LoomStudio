@echo off
setlocal
cd /d "%~dp0"
if not exist "build" mkdir "build" || exit /b 1
set "TEMP=%CD%\build"
set "TMP=%TEMP%"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if /i "%VSCMD_ARG_TGT_ARCH%"=="x64" goto ready
set "VS="
if exist "%VSWHERE%" for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VS=%%i"
if not defined VS (
  echo Install Visual Studio C++ Build Tools with the Windows SDK.
  exit /b 1
)
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
:ready
set "FLAGS=/nologo /std:c++17 /utf-8 /O2 /EHsc /W3 /MT"
set "LIBS=user32.lib gdi32.lib gdiplus.lib comdlg32.lib opengl32.lib comctl32.lib"
if /i "%~1"=="strain" goto strain
if /i "%~1"=="metrics" goto metrics
set "APP=LoomStudio"
if /i "%~1"=="movie" (
  set "FLAGS=%FLAGS% /DMAKE_MOVIE"
  set "APP=WindPreview"
) else if not "%~1"=="" (
  echo Usage: build.cmd [movie^|strain^|metrics]
  exit /b 1
)
rc /nologo /fo "build\shaders.res" "src\shaders.rc" || exit /b 1
cl %FLAGS% /DLOOM_EMBED_SHADERS /Fo"build\%APP%.obj" "src\main.cpp" "build\shaders.res" /Fe"build\%APP%.exe" %LIBS% || exit /b 1
echo Built build\%APP%.exe
exit /b 0
:strain
cl %FLAGS% /Fo"build\strain.obj" "src\strain.cpp" /Fe"build\strain.exe" || exit /b 1
exit /b 0
:metrics
cl %FLAGS% /Fo"build\metrics.obj" "src\metrics.cpp" /Fe"build\metrics.exe" gdiplus.lib || exit /b 1
exit /b 0
