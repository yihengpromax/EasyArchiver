@echo off
rem ---------------------------------------------------------------
rem  build_static.bat - build the single-file release exe
rem  Requires: static Qt at %QTROOT% and bit7z_mt.lib
rem  Output:   dist\EasyArchiver.exe   (no external dll needed)
rem ---------------------------------------------------------------
setlocal enabledelayedexpansion
call "%~dp0env.bat"

set "SRC=%~dp0.."
for %%i in ("%SRC%") do set "SRC=%%~fi"

set "BUILD=%SRC%\build\static_release"
if not exist "%BUILD%" mkdir "%BUILD%"

pushd "%BUILD%"

if not exist "%QTROOT%\lib\Qt6Core.lib" (
    echo [ERROR] static Qt not found: %QTROOT%
    popd & exit /b 1
)
if not exist "%SRC%\thrid_party\bit7z\lib\x64\Release\bit7z_mt.lib" (
    echo [ERROR] bit7z_mt.lib not found, run tools\build_bit7z_mt.bat first
    popd & exit /b 1
)

"%QTROOT%\bin\qmake.exe" "%SRC%\EasyArchiver.pro" CONFIG+=release CONFIG-=debug
if errorlevel 1 (echo [QMAKE FAILED] & popd & exit /b 1)

set "JOM=D:/Qt/Tools/QtCreator/bin/jom/jom.exe"
if exist "%JOM%" (
    "%JOM%" -j8
) else (
    nmake /nologo
)
if errorlevel 1 (echo [BUILD FAILED] & popd & exit /b 1)

popd
echo.
echo [OK] %SRC%\dist\EasyArchiver.exe
