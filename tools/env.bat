@echo off
rem ---------------------------------------------------------------
rem  env.bat - unified MSVC + Windows SDK + static Qt environment
rem  vcvars64 cannot locate the Windows SDK in this restricted
rem  shell (reg.exe blocked), so SDK paths are appended manually.
rem ---------------------------------------------------------------
call "C:/Program Files/Microsoft Visual Studio/2022/Community/VC/Auxiliary/Build/vcvars64.bat" >nul 2>&1

set "SDKROOT=C:/Program Files (x86)\Windows Kits\10"
set "SDKVER=10.0.26100.0"
set "QTROOT=D:/Qt/msvc/qt6.8.3-static-144"
set "QTROOT_SHARED=D:/Qt/6.8.3/msvc2022_64"

set "INCLUDE=%SDKROOT%\Include\%SDKVER%\ucrt;%SDKROOT%\Include\%SDKVER%\um;%SDKROOT%\Include\%SDKVER%\shared;%SDKROOT%\Include\%SDKVER%\winrt;%SDKROOT%\Include\%SDKVER%\cppwinrt;%INCLUDE%"
set "LIB=%SDKROOT%\Lib\%SDKVER%\ucrt\x64;%SDKROOT%\Lib\%SDKVER%\um\x64;%LIB%"
set "PATH=%SDKROOT%\bin\%SDKVER%\x64;%QTROOT%\bin;%QTROOT_SHARED%\bin;D:/Qt/Tools/QtCreator/bin/jom;%PATH%"
