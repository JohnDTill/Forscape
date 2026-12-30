@echo off
setlocal enabledelayedexpansion

REM Usage: createInstaller.bat [build_dir] [qt6_prefix]
REM Requires: cmake, windeployqt (Qt6), binarycreator (Qt IFW), python, and VCPKG_ROOT.

cd /d "%~dp0"
set "REPO_ROOT=%~dp0.."
set "BUILD_DIR=%~1"
if "%BUILD_DIR%"=="" set "BUILD_DIR=%REPO_ROOT%\build_installer"
set "QT6_PREFIX=%~2"
set "CMAKE_QT_ARG="
if "%QT6_PREFIX%"=="" if not defined CMAKE_PREFIX_PATH if not defined Qt6_DIR (
    for /f "delims=" %%P in ('python -c "import pathlib; kits=sorted(pathlib.Path(r'C:\Qt').glob('6.*/msvc*_64'), key=lambda p: tuple(int(x) for x in p.parent.name.split('.'))); print(kits[-1] if kits else '')"') do set "QT6_PREFIX=%%P"
)
if not "%QT6_PREFIX%"=="" (
    set "CMAKE_QT_ARG=-DCMAKE_PREFIX_PATH=%QT6_PREFIX%"
    set "PATH=%QT6_PREFIX%\bin;%PATH%"
) else if defined CMAKE_PREFIX_PATH (
    set "CMAKE_QT_ARG=-DCMAKE_PREFIX_PATH=%CMAKE_PREFIX_PATH%"
) else if defined Qt6_DIR (
    set "CMAKE_QT_ARG=-DQt6_DIR=%Qt6_DIR%"
)

where binarycreator.exe >nul 2>&1
if errorlevel 1 (
    for /f "delims=" %%I in ('python -c "import pathlib; bins=sorted([p/'bin' for p in pathlib.Path(r'C:\Qt\Tools\QtInstallerFramework').glob('*') if (p/'bin'/'binarycreator.exe').exists()], key=lambda p: tuple(int(x) for x in p.parent.name.split('.'))); print(bins[-1] if bins else '')"') do set "IFW_BIN=%%I"
    if defined IFW_BIN set "PATH=!IFW_BIN!;!PATH!"
)

if not defined VCPKG_ROOT (
    echo ERROR: VCPKG_ROOT environment variable is not set.
    exit /b 1
)

cmake -S "%REPO_ROOT%" -B "%BUILD_DIR%" ^
    -DCMAKE_BUILD_TYPE=Release ^
    -DCMAKE_TOOLCHAIN_FILE="%VCPKG_ROOT%\scripts\buildsystems\vcpkg.cmake" ^
    -DVCPKG_TARGET_TRIPLET=x64-windows-dynamic ^
    -DVCPKG_HOST_TRIPLET=x64-windows-dynamic ^
    %CMAKE_QT_ARG% ^
    -DBUILD_TESTING=OFF || exit /b 1

cmake --build "%BUILD_DIR%" --target Forscape --config Release --parallel || exit /b 1

if exist "%BUILD_DIR%\Release\Forscape.exe" (
    set "OUT_DIR=%BUILD_DIR%\Release"
) else (
    set "OUT_DIR=%BUILD_DIR%"
)

set "DATA_DIR=%~dp0packages\com.automath.forscape\data"
if exist "%DATA_DIR%" rmdir /s /q "%DATA_DIR%"
mkdir "%DATA_DIR%" || exit /b 1

copy /y "%OUT_DIR%\Forscape.exe" "%DATA_DIR%\" || exit /b 1
if exist "%OUT_DIR%\*.dll" copy /y "%OUT_DIR%\*.dll" "%DATA_DIR%\" || exit /b 1
if exist "%BUILD_DIR%\vcpkg_installed\x64-windows-dynamic\bin\*.dll" (
    copy /y "%BUILD_DIR%\vcpkg_installed\x64-windows-dynamic\bin\*.dll" "%DATA_DIR%\" || exit /b 1
)

windeployqt.exe --release --no-translations --no-compiler-runtime --no-system-d3d-compiler --no-opengl-sw "%DATA_DIR%\Forscape.exe" || exit /b 1

copy /y "%REPO_ROOT%\app\lambda.ico" "%~dp0config\lambda.ico" || exit /b 1
copy /y "%REPO_ROOT%\LICENSE" "%~dp0packages\com.automath.forscape\meta\LICENSE" || exit /b 1

python -c "import datetime, pathlib, re; root=pathlib.Path(r'%REPO_ROOT%'); m=re.search(r'project\(Forscape\s+VERSION\s+([0-9]+\.[0-9]+\.[0-9]+)', (root/'CMakeLists.txt').read_text(encoding='utf-8')); ver=m.group(1); today=datetime.date.today().isoformat(); [p.write_text(re.sub(r'<ReleaseDate>[^<]+</ReleaseDate>', f'<ReleaseDate>{today}</ReleaseDate>', re.sub(r'<Version>[^<]+</Version>', f'<Version>{ver}</Version>', p.read_text(encoding='utf-8'))), encoding='utf-8') for p in [root/'installer/config/config.xml', root/'installer/packages/com.automath.forscape/meta/package.xml']]" || exit /b 1

binarycreator.exe --verbose --offline-only -c config/config.xml -p packages ForscapeInstaller_Win64.exe || exit /b 1
