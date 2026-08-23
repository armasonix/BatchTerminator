#pragma once
#include <vector>
#include <string>
#include <windows.h>

struct ProcessEntry 
{
    DWORD pid;
    std::wstring exeName;
};

class ProcessEnumerator 
{
public:
    static std::vector<ProcessEntry> listByName(const std::wstring& exeName);
};