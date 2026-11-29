call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvarsall.bat" x64
cmake --build "E:\clientjoymax\Silkroad\_server_reconstruction_v2\build" --config Release --target test_packet_framing test_packet_serialization 2>&1
echo BUILD_EXIT_CODE=%ERRORLEVEL%