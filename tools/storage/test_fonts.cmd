@echo off
setlocal
set VSLANG=1033
call "C:\Program Files\Microsoft Visual Studio\18\Community\Common7\Tools\VsDevCmd.bat" -arch=arm64 -host_arch=arm64 >nul
if errorlevel 1 exit /b 1
cd /d "%~dp0..\.."
if not exist tests\build\sd-fonts mkdir tests\build\sd-fonts
set FONT_FLAGS=/nologo /MDd /utf-8 /DLV_CONF_INCLUDE_SIMPLE /DLV_KCONFIG_IGNORE /DLV_LVGL_H_INCLUDE_SIMPLE /I examples\esp-idf\03_esp-brookesia\managed_components\lvgl__lvgl /I desktop\build\words-ui
cl %FONT_FLAGS% /std:c11 /c /Dfont_cn_28=reference_cn_28 examples\esp-idf\03_esp-brookesia\components\brookesia_app_words\fonts\font_cn_28.c /Fotests\build\sd-fonts\ref28.obj
if errorlevel 1 exit /b 1
cl %FONT_FLAGS% /std:c11 /c /Dfont_cn_32=reference_cn_32 examples\esp-idf\03_esp-brookesia\components\brookesia_app_words\fonts\font_cn_32.c /Fotests\build\sd-fonts\ref32.obj
if errorlevel 1 exit /b 1
cl %FONT_FLAGS% /std:c11 /c examples\esp-idf\03_esp-brookesia\components\brookesia_app_words\fonts\font_cn_24.c /Fotests\build\sd-fonts\fallback.obj
if errorlevel 1 exit /b 1
cl %FONT_FLAGS% /std:c11 /c examples\esp-idf\03_esp-brookesia\components\device_resources\fonts\font_cn_28_sd.c /Fotests\build\sd-fonts\sd28.obj
if errorlevel 1 exit /b 1
cl %FONT_FLAGS% /std:c11 /c examples\esp-idf\03_esp-brookesia\components\device_resources\fonts\font_cn_32_sd.c /Fotests\build\sd-fonts\sd32.obj
if errorlevel 1 exit /b 1
cl %FONT_FLAGS% /EHsc /std:c++17 tests\sd_font_test.cpp tests\build\sd-fonts\ref28.obj tests\build\sd-fonts\ref32.obj tests\build\sd-fonts\fallback.obj tests\build\sd-fonts\sd28.obj tests\build\sd-fonts\sd32.obj desktop\build\words-ui\build-large\lvgl\lib\lvgl.lib /Fotests\build\sd-fonts\test.obj /Fetests\build\sd-fonts\test.exe
if errorlevel 1 exit /b 1
tests\build\sd-fonts\test.exe examples\esp-idf\03_esp-brookesia\components\device_resources\data\CN28.BIN examples\esp-idf\03_esp-brookesia\components\device_resources\data\CN32.BIN
