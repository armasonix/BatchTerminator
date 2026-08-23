#include "ProcessEnumerator.h"
#include "Utils.h"
#include <tlhelp32.h>

std::vector<ProcessEntry> ProcessEnumerator::listByName(const std::wstring& exeName) 
{
    std::vector<ProcessEntry> out;
    auto target = toLower(exeName);

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return out;

    PROCESSENTRY32W pe{}; pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) 
    {
        do 
        {
            std::wstring name = pe.szExeFile;
            if (toLower(name) == target) 
            {
                out.push_back({ pe.th32ProcessID, name });
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return out;
}