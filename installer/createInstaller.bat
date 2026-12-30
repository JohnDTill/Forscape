@echo off
setlocal enabledelayedexpansion

REM Usage: createInstaller.bat [build_dir]
REM Requires: cmake, windeployqt, binarycreator, python, and VCPKG_ROOT on PATH/env.

cd /d "%~dp0"
set "REPO_ROOT=%~dp0.."
set "BUILD_DIR=%~1"
if "%BUILD_DIR%"=="" set "BUILD_DIR=%REPO_ROOT%\build_installer"

if not defined VCPKG_ROOT (
    echo ERROR: VCPKG_ROOT environment variable is not set.
    exit /b 1
)

cmake -S "%REPO_ROOT%" -B "%BUILD_DIR%" ^
    -DCMAKE_TOOLCHAIN_FILE="%VCPKG_ROOT%\scripts\buildsystems\vcpkg.cmake" ^
    -DVCPKG_TARGET_TRIPLET=x64-windows-dynamic ^
    -DVCPKG_HOST_TRIPLET=x64-windows-dynamic ^
    -DBUILD_TESTING=OFF || exit /b 1

cmake --build "%BUILD_DIR%" --target Forscape --config Release --parallel || exit /b 1

set "DATA_DIR=%~dp0packages\com.automath.forscape\data"
if exist "%DATA_DIR%" rmdir /s /q "%DATA_DIR%"
mkdir "%DATA_DIR%" || exit /b 1

copy /y "%BUILD_DIR%\Release\Forscape.exe" "%DATA_DIR%\" || exit /b 1
if exist "%BUILD_DIR%\Release\*.dll" copy /y "%BUILD_DIR%\Release\*.dll" "%DATA_DIR%\" || exit /b 1
if exist "%BUILD_DIR%\vcpkg_installed\x64-windows-dynamic\bin\*.dll" (
    copy /y "%BUILD_DIR%\vcpkg_installed\x64-windows-dynamic\bin\*.dll" "%DATA_DIR%\" || exit /b 1
)

windeployqt.exe --release --no-translations "%DATA_DIR%\Forscape.exe" || exit /b 1

copy /y "%REPO_ROOT%\app\lambda.ico" "%~dp0config\lambda.ico" || exit /b 1
copy /y "%REPO_ROOT%\LICENSE" "%~dp0packages\com.automath.forscape\meta\LICENSE" || exit /b 1

python -c "import datetime, pathlib, re; root=pathlib.Path(r'%REPO_ROOT%'); m=re.search(r'project\(Forscape\s+VERSION\s+([0-9]+\.[0-9]+\.[0-9]+)', (root/'CMakeLists.txt').read_text(encoding='utf-8')); ver=m.group(1); today=datetime.date.today().isoformat(); [p.write_text(re.sub(r'<ReleaseDate>[^<]+</ReleaseDate>', f'<ReleaseDate>{today}</ReleaseDate>', re.sub(r'<Version>[^<]+</Version>', f'<Version>{ver}</Version>', p.read_text(encoding='utf-8'))), encoding='utf-8') for p in [root/'installer/config/config.xml', root/'installer/packages/com.automath.forscape/meta/package.xml']]" || exit /b 1

binarycreator.exe --verbose --offline-only -c config/config.xml -p packages ForscapeInstaller_Win64.exe || exit /b 1
