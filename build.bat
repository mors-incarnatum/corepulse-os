@echo off
setlocal EnableDelayedExpansion
title CorePulse OS - Build Tool

set "ROOT_DIR=%~dp0"
set "VcxProj=%ROOT_DIR%corepulse-os.vcxproj"

if not exist "%VcxProj%" (
    echo [ERROR] Project file %VcxProj% not found.
    exit /b 1
)

call :FindMSBuild
if errorlevel 1 exit /b 1

if /i "%~1"=="debug" goto BuildDebugCLI
if /i "%~1"=="release" goto BuildReleaseCLI
if /i "%~1"=="clean" goto CleanAllCLI
if not "%~1"=="" (
    echo [ERROR] Unknown argument: %~1
    echo Usage: build.bat [debug^|release^|clean]
    exit /b 1
)

:Menu
cls
echo ===================================================
echo   CorePulse OS - Build & Launch Manager
echo ===================================================
echo.
echo   [1] Build Debug (x64)
echo   [2] Build Release (x64)
echo   [3] Run Debug
echo   [4] Run Release
echo   [5] Clean
echo   [6] Exit
echo.
echo ===================================================
set /p choice="Select an option (1-6): "

if "%choice%"=="1" goto BuildDebugMenu
if "%choice%"=="2" goto BuildReleaseMenu
if "%choice%"=="3" goto RunDebug
if "%choice%"=="4" goto RunRelease
if "%choice%"=="5" goto CleanAllMenu
if "%choice%"=="6" goto Exit
goto Menu

:FindMSBuild
set "VswherePath=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VswherePath%" set "VswherePath=%ProgramFiles%\Microsoft Visual Studio\Installer\vswhere.exe"

if not exist "%VswherePath%" (
    echo [ERROR] Visual Studio Installer vswhere.exe not found.
    exit /b 1
)

set "VSInstallDir="
for /f "usebackq tokens=*" %%i in (`"%VswherePath%" -latest -products * -requires Microsoft.Component.MSBuild -property installationPath`) do (
    set "VSInstallDir=%%i"
)

if "%VSInstallDir%"=="" (
    echo [ERROR] Visual Studio with MSBuild component not found.
    exit /b 1
)

set "MsBuildExe=%VSInstallDir%\MSBuild\Current\Bin\amd64\MSBuild.exe"
if not exist "%MsBuildExe%" set "MsBuildExe=%VSInstallDir%\MSBuild\Current\Bin\MSBuild.exe"

if not exist "%MsBuildExe%" (
    echo [ERROR] MSBuild.exe not found under Visual Studio installation.
    exit /b 1
)
exit /b 0

:BuildDebugCLI
echo [INFO] Building Debug (x64)...
"%MsBuildExe%" "%VcxProj%" /p:Configuration=Debug /p:Platform=x64
exit /b %ERRORLEVEL%

:BuildReleaseCLI
echo [INFO] Building Release (x64)...
"%MsBuildExe%" "%VcxProj%" /p:Configuration=Release /p:Platform=x64
exit /b %ERRORLEVEL%

:CleanAllCLI
echo [INFO] Cleaning Debug and Release (x64)...
"%MsBuildExe%" "%VcxProj%" /t:Clean /p:Configuration=Debug /p:Platform=x64
if errorlevel 1 exit /b %ERRORLEVEL%
"%MsBuildExe%" "%VcxProj%" /t:Clean /p:Configuration=Release /p:Platform=x64
exit /b %ERRORLEVEL%

:BuildDebugMenu
echo.
echo [INFO] Building Debug (x64)...
"%MsBuildExe%" "%VcxProj%" /p:Configuration=Debug /p:Platform=x64
if %ERRORLEVEL% equ 0 (
    echo [SUCCESS] Debug build completed successfully.
) else (
    echo [ERROR] Debug build failed.
)
pause
goto Menu

:BuildReleaseMenu
echo.
echo [INFO] Building Release (x64)...
"%MsBuildExe%" "%VcxProj%" /p:Configuration=Release /p:Platform=x64
if %ERRORLEVEL% equ 0 (
    echo [SUCCESS] Release build completed successfully.
) else (
    echo [ERROR] Release build failed.
)
pause
goto Menu

:RunDebug
echo.
set "EXE_PATH=%ROOT_DIR%x64\Debug\corepulse-os.exe"
if exist "%EXE_PATH%" (
    echo [INFO] Launching Debug build...
    start "" /D "%ROOT_DIR%" "%EXE_PATH%"
) else (
    echo [ERROR] Debug executable not found at %EXE_PATH%. Build it first.
    pause
)
goto Menu

:RunRelease
echo.
set "EXE_PATH=%ROOT_DIR%x64\Release\corepulse-os.exe"
if exist "%EXE_PATH%" (
    echo [INFO] Launching Release build...
    start "" /D "%ROOT_DIR%" "%EXE_PATH%"
) else (
    echo [ERROR] Release executable not found at %EXE_PATH%. Build it first.
    pause
)
goto Menu

:CleanAllMenu
echo.
echo [INFO] Cleaning Debug and Release (x64)...
"%MsBuildExe%" "%VcxProj%" /t:Clean /p:Configuration=Debug /p:Platform=x64
"%MsBuildExe%" "%VcxProj%" /t:Clean /p:Configuration=Release /p:Platform=x64
echo [INFO] Clean completed.
pause
goto Menu

:Exit
endlocal
exit /b 0
