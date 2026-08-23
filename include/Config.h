#pragma once
#include <string>
#include <unordered_map>

struct Config 
{
    std::wstring processName = L"mayabatch.exe";
    int intervalMs = 10000;
    int windowSize = 6;
    double cpuThresholdPercent = 0.5; // %
    size_t memDeltaMB = 2;            // MB
    size_t ioDeltaMB = 1;             // MB (read+write)
    int minAgeSec = 300;              // return process
    int graceSinceCpuSec = 120;       // ho much without CPU activity before kill
    std::wstring logPath = L"batchTerminator.log";
    bool detach = false;

    static Config FromArgs(int argc, wchar_t** argv);
};