call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvarsall.bat" x64
cmake --build "E:\clientjoymax\Silkroad\_server_reconstruction_v2\build" --config Release --target isro_server 2>&1
echo BUILD_EXIT_CODE=%ERRORLEVEL%
ctest --test-dir "E:\clientjoymax\Silkroad\_server_reconstruction_v2\build" --output-on-failure 2>&1
echo TEST_EXIT_CODE=%ERRORLEVEL%