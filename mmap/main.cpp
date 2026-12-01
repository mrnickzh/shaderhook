#include "ManualMapInjection.h"
#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <Windows.h>
#include <TlHelp32.h>

/**
 * Example program demonstrating how to use the ManualMap DLL Injection library
 * 
 * This example shows:
 * 1. How to find a process by name
 * 2. How to load a DLL file into memory
 * 3. How to inject the DLL using manual mapping
 * 4. How to clean up after injection
 */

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
    std::cout << "=================================================\n";
    std::cout << "  ManualMap DLL Injection - Example Program\n";
    std::cout << "=================================================\n\n";
    
    // Check command line arguments
    if (argc < 3) {
        std::cout << "Usage: " << argv[0] << " <process_name> <dll_path>\n";
        std::cout << "Example: " << argv[0] << " notepad.exe MyDll.dll\n\n";
        std::cout << "Arguments:\n";
        std::cout << "  process_name - Name of the target process (e.g., notepad.exe)\n";
        std::cout << "  dll_path     - Path to the DLL to inject\n";
        return 1;
    }
    
    std::string processName = argv[1];
    std::string dllPath = argv[2];
    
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
    
    // Step 5: Wait and cleanup
    std::cout << "[5/5] Press Enter to clean up and exit...\n";
    std::cin.get();
    
    std::cout << "      Performing cleanup...\n";
    Inject::PerformCleanup();
    std::cout << "      Cleanup complete\n\n";
    
    CloseHandle(hProcess);
    
    std::cout << "=================================================\n";
    std::cout << "  Injection completed successfully!\n";
    std::cout << "=================================================\n";
    
    return 0;
}
