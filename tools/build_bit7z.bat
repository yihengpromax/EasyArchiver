@echo off
rem ---------------------------------------------------------------
rem  build_bit7z.bat
rem  Rebuild bit7z with the local MSVC toolset.
rem
rem  usage: tools\build_bit7z.bat [bit7z-src-dir] [mt|md]
rem    mt (default) -> bit7z_mt.lib  (/MT, for static Qt builds)
rem    md           -> bit7z_md.lib  (/MD, for shared Qt builds)
rem  output: <src>\build_<mt|md>\bit7z_<mt|md>.lib
rem ---------------------------------------------------------------
setlocal
set "SRC=%~1"
if "%SRC%"=="" set "SRC=D:/MyCode/github/bit7z-4.1.0"
set "CRT=%~2"
if "%CRT%"=="" set "CRT=mt"

if not exist "%SRC%\src\bit7zlibrary.cpp" (
    echo [ERROR] bit7z source not found: %SRC%
    exit /b 1
)

if /i "%CRT%"=="mt" (
    set "RUNTIME=/MT"
    set "SUFFIX=mt"
) else (
    set "RUNTIME=/MD"
    set "SUFFIX=md"
)

call "%~dp0env.bat"

rem Chinese/emoji entry names make item.extension() throw error 1113 without this fix.
findstr /c:"tstringToPath( name() )" "%SRC%\src\bitarchiveitem.cpp" >nul 2>&1
if errorlevel 1 (
    echo [WARN] bit7z source lacks the UTF-8 extension fix; apply tools\patches\bit7z-extension-utf8.patch
)

set "OUT=%SRC%\build_%SUFFIX%"
if not exist "%OUT%" mkdir "%OUT%"
pushd "%OUT%"

set "CFLAGS=/nologo /c %RUNTIME% /O2 /std:c++17 /EHsc /utf-8 /W0 /DNDEBUG /DBIT7Z_AUTO_FORMAT /DBIT7Z_DETECT_FROM_EXTENSION /D_CRT_DECLARE_NONSTDC_NAMES=0 /DUNICODE /D_UNICODE /DWIN32_LEAN_AND_MEAN /DNOMINMAX /DWIN64"
set "INCS=/I"%SRC%\include" /I"%SRC%\include\bit7z" /I"%SRC%\include\CPP" /I"%SRC%\src""

cl %CFLAGS% %INCS% "%SRC%\src\*.cpp"
if errorlevel 1 (echo [ERROR] compile src failed & popd & exit /b 1)

cl %CFLAGS% %INCS% "%SRC%\src\internal\*.cpp"
if errorlevel 1 (echo [ERROR] compile internal failed & popd & exit /b 1)

dir /b "*.obj" > objs.rsp
lib /nologo /OUT:"%OUT%\bit7z_%SUFFIX%.lib" @objs.rsp
if errorlevel 1 (echo [ERROR] lib failed & popd & exit /b 1)

popd
echo [OK] %OUT%\bit7z_%SUFFIX%.lib
endlocal
