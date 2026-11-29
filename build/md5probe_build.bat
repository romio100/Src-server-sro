@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" > vcvars_out.txt 2>&1
cd /d E:\clientjoymax\Silkroad\_server_reconstruction_v2\build
cl /nologo /std:c++17 /EHsc /O2 /I ..\src md5probe.cpp ..\src\common\md5.cpp /Fe:md5probe.exe
echo CL_EXIT=%ERRORLEVEL%
