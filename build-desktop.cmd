@echo off
setlocal
cd /d "%~dp0"
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=arm64 -host_arch=arm64 >nul
if errorlevel 1 exit /b 1
if not exist "tests\build" mkdir "tests\build"
cl /nologo /std:c++17 /EHsc /MT /W4 /WX /I examples\esp-idf\03_esp-brookesia\components\brookesia_app_blocks tests\blocks_engine_test.cpp /Fo:tests\build\ /Fe:tests\build\blocks_engine_test.exe
if errorlevel 1 exit /b 1
tests\build\blocks_engine_test.exe
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /MT /W4 /WX /I examples\esp-idf\03_esp-brookesia\components\brookesia_app_blocks tests\blocks_buttons_test.cpp /Fo:tests\build\ /Fe:tests\build\blocks_buttons_test.exe
if errorlevel 1 exit /b 1
tests\build\blocks_buttons_test.exe
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /MT /W4 /WX /I examples\esp-idf\03_esp-brookesia\components\brookesia_app_words tests\vocab_engine_test.cpp /Fo:tests\build\ /Fe:tests\build\vocab_engine_test.exe
if errorlevel 1 exit /b 1
tests\build\vocab_engine_test.exe
if errorlevel 1 exit /b 1
cl /nologo /std:c++17 /EHsc /MT /W4 /WX /I examples\esp-idf\03_esp-brookesia\components\brookesia_app_math tests\math_engine_test.cpp /Fo:tests\build\ /Fe:tests\build\math_engine_test.exe
if errorlevel 1 exit /b 1
tests\build\math_engine_test.exe
if errorlevel 1 exit /b 1
if not exist "desktop\build" mkdir "desktop\build"
cl /nologo /std:c++17 /EHsc /MT /W4 /WX /I examples\esp-idf\03_esp-brookesia\components\brookesia_app_blocks desktop\blocks_preview.cpp /Fo:desktop\build\ /Fe:desktop\build\BlocksPreview.exe /link /SUBSYSTEM:WINDOWS user32.lib gdi32.lib
exit /b %errorlevel%
