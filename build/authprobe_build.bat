@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" > vcvars_out.txt 2>&1
cd /d E:\clientjoymax\Silkroad\_server_reconstruction_v2\build
cl /nologo /std:c++17 /EHsc /O2 /MD /I ..\src authprobe.cpp /Fe:authprobe.exe /link Release\isro_server_core.lib Release\isro_db.lib Release\isro_network.lib Release\isro_common.lib Release\isro_protocol.lib Release\isro_security.lib odbc32.lib ws2_32.lib
echo CL_EXIT=%ERRORLEVEL%
