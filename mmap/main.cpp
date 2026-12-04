#include "ManualMapInjection.h"
#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <Windows.h>
#include <TlHelp32.h>

bool launchBatchFile(const std::string& batFilePath) {
    // Extra outer quotes ensure cmd.exe handles paths with spaces properly
    std::string cmd = "cmd.exe /C \"" + batFilePath + "\"";

    STARTUPINFOA si;
    PROCESS_INFORMATION pi;
    ZeroMemory(&si, sizeof(si));
    si.cb = sizeof(si);
    ZeroMemory(&pi, sizeof(pi));

    // Use CREATE_NO_WINDOW to hide the black console window, 
    // or 0 / CREATE_NEW_CONSOLE if you want to see batch output.
    BOOL success = CreateProcessA(
        nullptr,
        &cmd[0],
        nullptr,
        nullptr,
        FALSE,
        CREATE_NO_WINDOW,
        nullptr,
        nullptr,
        &si,
        &pi
    );

    if (success) {
        // Closing handles detaches the process; it keeps running while your C++ app continues
        CloseHandle(pi.hProcess);
        CloseHandle(pi.hThread);
        return true;
    }

    std::cerr << "Failed to launch batch file. Error: " << GetLastError() << '\n';
    return false;
}

// Helper function to find a process ID by process name
DWORD FindProcessByName(const std::wstring& processName) {
    PROCESSENTRY32W pe32 = { sizeof(PROCESSENTRY32W) };
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    
    if (hSnapshot == INVALID_HANDLE_VALUE) {
        return 0;
    }
    
    DWORD pid = 0;
    if (Process32FirstW(hSnapshot, &pe32)) {
        do {
            if (processName == pe32.szExeFile) {
                pid = pe32.th32ProcessID;
                break;
            }
        } while (Process32NextW(hSnapshot, &pe32));
    }
    
    CloseHandle(hSnapshot);
    return pid;
}

// Helper function to load a DLL file into memory
std::vector<BYTE> LoadDllFile(const std::string& filePath) {
    std::ifstream file(filePath, std::ios::binary | std::ios::ate);
    
    if (!file.is_open()) {
        return {};
    }
    
    std::streamsize fileSize = file.tellg();
    file.seekg(0, std::ios::beg);
    
    std::vector<BYTE> buffer(fileSize);
    if (!file.read(reinterpret_cast<char*>(buffer.data()), fileSize)) {
        return {};
    }
    
    return buffer;
}

int main(int argc, char* argv[]) {
    std::cout << "Launching SZ...\n";
	
	launchBatchFile("sz_launch.bat");
	
	Sleep(5000);
    
    std::string processName = "stalzonew.exe";
    std::string dllPath = "mylib.dll";
    
    std::cout << "Target Process: " << processName << "\n";
    std::cout << "DLL to Inject: " << dllPath << "\n\n";
    
    // Step 1: Find the target process
    std::cout << "[1/5] Searching for process...\n";
    std::wstring wProcessName(processName.begin(), processName.end());
    DWORD targetPID = FindProcessByName(wProcessName);
    
    if (targetPID == 0) {
        std::cerr << "ERROR: Process '" << processName << "' not found!\n";
        std::cerr << "Please make sure the process is running.\n";
        return 1;
    }
    
    std::cout << "      Found process with PID: " << targetPID << "\n\n";
    
    // Step 2: Open the target process
    std::cout << "[2/5] Opening target process...\n";
    HANDLE hProcess = OpenProcess(PROCESS_ALL_ACCESS, FALSE, targetPID);
    
    if (!hProcess || hProcess == INVALID_HANDLE_VALUE) {
        std::cerr << "ERROR: Failed to open process!\n";
        std::cerr << "Try running this program as Administrator.\n";
        return 1;
    }
    
    std::cout << "      Process opened successfully\n\n";
    
    // Step 3: Load the DLL file
    std::cout << "[3/5] Loading DLL file...\n";
    std::vector<BYTE> dllData = LoadDllFile(dllPath);
    
    if (dllData.empty()) {
        std::cerr << "ERROR: Failed to load DLL file!\n";
        std::cerr << "Please check that the file exists and is accessible.\n";
        CloseHandle(hProcess);
        return 1;
    }
    
    std::cout << "      DLL loaded (" << dllData.size() << " bytes)\n\n";
    
    // Step 4: Inject the DLL
    std::cout << "[4/5] Injecting DLL using manual mapping...\n";
    bool success = Inject::InjectDllData(hProcess, dllData.data(), dllData.size(), processName.c_str());
    
    if (!success) {
        std::cerr << "ERROR: DLL injection failed!\n";
        std::cerr << "Possible reasons:\n";
        std::cerr << "  - Target process is 32-bit (only 64-bit supported)\n";
        std::cerr << "  - DLL is invalid or corrupted\n";
        std::cerr << "  - Anti-virus or security software blocked the injection\n";
        CloseHandle(hProcess);
        return 1;
    }
    
    std::cout << "      DLL injected successfully!\n";
    std::cout << "      Active injections: " << Inject::GetTrackedInjectionCount() << "\n\n";
    
    // // Step 5: Wait and cleanup
    // std::cout << "[5/5] Press Enter to clean up and exit...\n";
    // std::cin.get();
    
    // std::cout << "      Performing cleanup...\n";
    // Inject::PerformCleanup();
    // std::cout << "      Cleanup complete\n\n";
    
    // CloseHandle(hProcess);
    
    // std::cout << "=================================================\n";
    // std::cout << "  Injection completed successfully!\n";
    // std::cout << "=================================================\n";
    
    return 0;
}
