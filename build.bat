@echo off
setlocal EnableExtensions
title CorePulse OS - Build Tool

set "ROOT_DIR=%~dp0"
set "VcxProj=%ROOT_DIR%corepulse-os.vcxproj"

if not exist "%VcxProj%" (
    echo [ERROR] Project file %VcxProj% not found.
    exit /b 1
)

call :FindVS
if errorlevel 1 exit /b 1

if /i "%~1"=="debug" goto BuildDebugCLI
if /i "%~1"=="release" goto BuildReleaseCLI
if /i "%~1"=="test" goto BuildTestCLI
if /i "%~1"=="clean" goto CleanAllCLI
if not "%~1"=="" (
    echo [ERROR] Unknown argument: %~1
    echo Usage: build.bat [debug^|release^|test^|clean]
    exit /b 1
)

:Menu
cls
echo ===================================================
echo   CorePulse OS - Build ^& Launch Manager
echo ===================================================
echo.
echo   [1] Build Debug (x64)
echo   [2] Build Release (x64)
echo   [3] Run Debug
echo   [4] Run Release
echo   [5] Run Headless Tests
echo   [6] Clean
echo   [7] Exit
echo.
echo ===================================================
set /p choice="Select an option (1-7): "

if "%choice%"=="1" goto BuildDebugMenu
if "%choice%"=="2" goto BuildReleaseMenu
if "%choice%"=="3" goto RunDebug
if "%choice%"=="4" goto RunRelease
if "%choice%"=="5" goto RunTestsMenu
if "%choice%"=="6" goto CleanAllMenu
if "%choice%"=="7" goto Exit
goto Menu

:FindVS
set "VswherePath=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VswherePath%" set "VswherePath=%ProgramFiles%\Microsoft Visual Studio\Installer\vswhere.exe"

if not exist "%VswherePath%" (
    echo [ERROR] Visual Studio Installer vswhere.exe not found.
    exit /b 1
)

set "COREPULSE_VS_DIR="
for /f "usebackq tokens=*" %%i in (`"%VswherePath%" -latest -products * -requires Microsoft.Component.MSBuild -property installationPath`) do (
    set "COREPULSE_VS_DIR=%%i"
)

if "%COREPULSE_VS_DIR%"=="" (
    echo [ERROR] Visual Studio with MSBuild component not found.
    exit /b 1
)

set "MsBuildExe=%COREPULSE_VS_DIR%\MSBuild\Current\Bin\amd64\MSBuild.exe"
if not exist "%MsBuildExe%" set "MsBuildExe=%COREPULSE_VS_DIR%\MSBuild\Current\Bin\MSBuild.exe"

if not exist "%MsBuildExe%" (
    echo [ERROR] MSBuild.exe not found under Visual Studio installation.
    exit /b 1
)

set "Vcvars64=%COREPULSE_VS_DIR%\VC\Auxiliary\Build\vcvars64.bat"
exit /b 0

:BuildDebugCLI
echo [INFO] Building Debug (x64)...
"%MsBuildExe%" "%VcxProj%" /p:Configuration=Debug /p:Platform=x64
exit /b %ERRORLEVEL%

:BuildReleaseCLI
echo [INFO] Building Release (x64)...
"%MsBuildExe%" "%VcxProj%" /p:Configuration=Release /p:Platform=x64
exit /b %ERRORLEVEL%

:BuildTestCLI
call :RunHeadlessTests
exit /b %ERRORLEVEL%

:CleanAllCLI
echo [INFO] Cleaning Debug, Release, and build intermediates...
"%MsBuildExe%" "%VcxProj%" /t:Clean /p:Configuration=Debug /p:Platform=x64
if errorlevel 1 exit /b %ERRORLEVEL%
"%MsBuildExe%" "%VcxProj%" /t:Clean /p:Configuration=Release /p:Platform=x64
if errorlevel 1 exit /b %ERRORLEVEL%
if exist "%ROOT_DIR%build" rmdir /s /q "%ROOT_DIR%build"
exit /b 0

:RunHeadlessTests
if not exist "%Vcvars64%" (
    echo [ERROR] vcvars64.bat not found at %Vcvars64%.
    exit /b 1
)
if not exist "%ROOT_DIR%build\tests\obj" mkdir "%ROOT_DIR%build\tests\obj"
echo [INFO] Compiling headless kernel and controller tests...
where cl >nul 2>&1
if errorlevel 1 (
    call "%Vcvars64%"
)
where cl >nul 2>&1
if errorlevel 1 (
    echo [ERROR] Failed to initialize VC++ x64 environment from: %Vcvars64%
    exit /b 1
)
cl /nologo /std:c++20 /EHsc /W3 /MD /O2 /utf-8 ^
    /I"%ROOT_DIR%src" ^
    /Fo"%ROOT_DIR%build\tests\obj\\" ^
    /Fe"%ROOT_DIR%build\tests\kernel_tests.exe" ^
    "%ROOT_DIR%tests\kernel_tests.cpp" ^
    "%ROOT_DIR%src\common\PathResolver.cpp" ^
    "%ROOT_DIR%src\kernel\*.cpp" ^
    "%ROOT_DIR%src\controller\*.cpp"
if errorlevel 1 (
    echo [ERROR] Headless test compilation failed.
    exit /b 1
)
echo [INFO] Running kernel_tests.exe...
"%ROOT_DIR%build\tests\kernel_tests.exe"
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

:RunTestsMenu
echo.
call :RunHeadlessTests
if %ERRORLEVEL% equ 0 (
    echo [SUCCESS] All headless tests passed.
) else (
    echo [ERROR] Headless tests failed.
)
pause
goto Menu

:CleanAllMenu
echo.
call :CleanAllCLI
echo [INFO] Clean completed.
pause
goto Menu

:Exit
endlocal
exit /b 0
