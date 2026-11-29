@echo off
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvarsall.bat" x64
cmake --build "E:\clientjoymax\Silkroad\_server_reconstruction_v2\build" --config Release --target test_log_store
echo BUILD_EXIT=%ERRORLEVEL%
ctest --test-dir "E:\clientjoymax\Silkroad\_server_reconstruction_v2\build" -R test_log_store --output-on-failure
echo TEST_EXIT=%ERRORLEVEL%
