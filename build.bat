@echo off
setlocal enabledelayedexpansion

echo ===================================================
echo   Building Xingzhe-PC
echo ===================================================

:: 1. Find Visual Studio installation via vswhere
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" set "VSWHERE=%ProgramFiles%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo [ERROR] Visual Studio installer / vswhere.exe not found.
    exit /b 1
)

"%VSWHERE%" -latest -property installationPath > "%TEMP%\vsinstall.txt"
set /p VSINSTALL=<"%TEMP%\vsinstall.txt"
del "%TEMP%\vsinstall.txt" >nul 2>&1

if not defined VSINSTALL (
    echo [ERROR] Could not detect Visual Studio installation path.
    exit /b 1
)

:: 2. Initialize 64-bit developer environment if not already loaded
if not defined DevEnvDir (
    call "%VSINSTALL%\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
    if errorlevel 1 (
        echo [ERROR] Failed to initialize x64 developer environment.
        exit /b 1
    )
)

:: 3. Terminate running instance if any to avoid link lock
taskkill /F /IM xingzhe_pc.exe >nul 2>&1

:: 4. Generate build files if missing
if not exist "build\CMakeCache.txt" (
    echo [*] Configuring CMake project [Debug / Dev]...
    where ninja >nul 2>&1
    if not errorlevel 1 (
        cmake -B build -S . -G "Ninja Multi-Config" -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
    ) else (
        cmake -B build -S . -DCMAKE_BUILD_TYPE=Debug -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
    )
    if errorlevel 1 (
        echo [ERROR] CMake configuration failed.
        exit /b 1
    )
)

:: 5. Compile and link [Debug / Dev]
echo [*] Building executable [Debug / Dev]...
cmake --build build --config Debug
if errorlevel 1 (
    echo [ERROR] Build failed.
    exit /b 1
)

:: 6. Copy compile_commands.json to root directory of Xingzhe-PC
if exist "build\compile_commands.json" (
    echo [*] Copying compile_commands.json to root directory...
    copy /y "build\compile_commands.json" "%~dp0compile_commands.json" >nul
    if not errorlevel 1 (
        echo [SUCCESS] Copied compile_commands.json to project root!
    )
)

echo.
echo [SUCCESS] Build finished successfully!
echo Binary: build\Debug\xingzhe_pc.exe
exit /b 0
