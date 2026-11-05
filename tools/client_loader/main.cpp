#include <windows.h>
#include <iostream>
#include <fstream>
#include <string>
#include <chrono>
#include <thread>

static void log(const std::string& msg) {
    std::ofstream out("loader.log", std::ios::app);
    if (out) out << msg << std::endl;
    std::cout << msg << std::endl;
}

int main(int argc, char** argv) {
    std::string clientPath = "E:/clientjoymax/Silkroad/sro_client.exe";
    std::string workDir = "E:/clientjoymax/Silkroad";
    std::string args = "";
    for (int i = 1; i < argc; ++i) {
        std::string a = argv[i];
        if (a == "--client" && i + 1 < argc) clientPath = argv[++i];
        else if (a == "--workdir" && i + 1 < argc) workDir = argv[++i];
        else if (a == "--args" && i + 1 < argc) args = argv[++i];
        else log("Unknown argument: " + a);
    }

    log("Loader starting");
    log("Client: " + clientPath);
    log("WorkDir: " + workDir);
    log("Args: " + args);

    if (GetFileAttributesA(clientPath.c_str()) == INVALID_FILE_ATTRIBUTES) {
        log("ERROR: client executable not found");
        return 1;
    }

    STARTUPINFOA si{};
    si.cb = sizeof(si);
    PROCESS_INFORMATION pi{};
    std::string cmdLine = "\"" + clientPath + "\"";
    if (!args.empty()) cmdLine += " " + args;

    BOOL ok = CreateProcessA(
        clientPath.c_str(),
        cmdLine.data(),
        nullptr, nullptr, FALSE,
        0, nullptr, workDir.c_str(),
        &si, &pi);

    if (!ok) {
        log("ERROR: CreateProcess failed: " + std::to_string(GetLastError()));
        return 1;
    }

    log("Started sro_client.exe PID=" + std::to_string(pi.dwProcessId));

    for (int i = 0; i < 10; ++i) {
        DWORD code = 0;
        if (GetExitCodeProcess(pi.hProcess, &code) && code != STILL_ACTIVE) {
            log("Client exited early with code: " + std::to_string(code));
            CloseHandle(pi.hThread);
            CloseHandle(pi.hProcess);
            return (int)code;
        }
        std::this_thread::sleep_for(std::chrono::seconds(1));
    }

    DWORD code = 0;
    if (GetExitCodeProcess(pi.hProcess, &code) && code != STILL_ACTIVE) {
        log("Client exited with code: " + std::to_string(code));
    } else {
        log("Client is still running (PID=" + std::to_string(pi.dwProcessId) + ")");
    }

    CloseHandle(pi.hThread);
    CloseHandle(pi.hProcess);
    return 0;
}