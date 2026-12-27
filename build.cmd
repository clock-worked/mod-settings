@echo off
rem Usage: build.cmd <path to VISE source> <output folder>
setlocal
set "SRC=%~dp0"
set "VISE=%~f1"
set "OUT=%~f2"
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
if not exist "%OUT%\plugins" mkdir "%OUT%\plugins"
cd /d "%OUT%" || exit /b 1
set "FLAGS=/nologo /std:c++20 /O2 /MT /EHsc /W4 /WX /permissive- /utf-8 /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /I"%VISE%\sdk\include" /I"%VISE%\core\include" /I"%SRC%sdk\cpp""
cl %FLAGS% "%SRC%tests\test.cpp" /Fe:test.exe /link user32.lib gdi32.lib || exit /b 1
.\test.exe "%SRC%." || exit /b 1
cl %FLAGS% /LD "%SRC%src\mod_settings.cpp" /Fo:plugin.obj /Fe:plugins\mod-settings.asi /link /IMPLIB:plugin.lib user32.lib gdi32.lib || exit /b 1
cl %FLAGS% /LD "%SRC%examples\cpp_mod.cpp" /Fo:example.obj /Fe:example.asi /link /IMPLIB:example.lib || exit /b 1
cl %FLAGS% /LD "%SRC%examples\own_page.cpp" /Fo:own_page.obj /Fe:own_page.asi /link /IMPLIB:own_page.lib user32.lib
exit /b %errorlevel%
