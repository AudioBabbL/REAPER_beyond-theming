@echo off
setlocal
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
cl /nologo /EHsc /LD src\reaper_ui_helper.cpp /I REAPER_SDK /link /OUT:reaper_ui_helper.dll
endlocal
