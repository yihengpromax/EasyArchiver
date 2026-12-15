@echo off
rem Keep the old entry point working: rebuild the /MT library.
call "%~dp0build_bit7z.bat" %1 mt
