@echo off
rem ---------------------------------------------------------------
rem  build_dynamic.bat - fast dev build against the shared Qt
rem  Output: dist\EasyArchiver.exe (+ Qt dlls via windeployqt)
rem ---------------------------------------------------------------
setlocal
call "%~dp0env.bat"

set "SRC=%~dp0.."
for %%i in ("%SRC%") do set "SRC=%%~fi"

set "BUILD=%SRC%\build\shared_release"
if not exist "%BUILD%" mkdir "%BUILD%"
pushd "%BUILD%"

"%QTROOT_SHARED%\bin\qmake.exe" "%SRC%\EasyArchiver.pro" CONFIG+=release
if errorlevel 1 (echo [QMAKE FAILED] & popd & exit /b 1)

set "JOM=D:/Qt/Tools/QtCreator/bin/jom/jom.exe"
if exist "%JOM%" ("%JOM%" -j8) else (nmake /nologo)
if errorlevel 1 (echo [BUILD FAILED] & popd & exit /b 1)

popd
echo [OK] %SRC%\dist_shared\EasyArchiver.exe   (dev build, needs Qt dlls; release exe stays in dist\)
