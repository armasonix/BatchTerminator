#include "Config.h"
#include <cwchar>

static std::wstring getVal(const std::unordered_map<std::wstring, std::wstring>& m,
    const std::wstring& key, const std::wstring& def = L"") 
{
    auto it = m.find(key);
    return (it == m.end()) ? def : it->second;
}

static int toInt(const std::wstring& s, int def) 
{
    if (s.empty()) return def;
    return _wtoi(s.c_str());
}

static double toDouble(const std::wstring& s, double def) 
{
    if (s.empty()) return def;
    return wcstod(s.c_str(), nullptr);
}

static std::unordered_map<std::wstring, std::wstring> parseArgs(int argc, wchar_t** argv) 
{
    std::unordered_map<std::wstring, std::wstring> m;
    for (int i = 1; i < argc; ++i) 
    {
        std::wstring a = argv[i];
        if (a.rfind(L"--", 0) == 0) 
        {
            auto eq = a.find(L'=');
            if (eq != std::wstring::npos) 
            {
                m[a.substr(2, eq - 2)] = a.substr(eq + 1);
            }
            else 
            {
                m[a.substr(2)] = L"true";
            }
        }
    }
    return m;
}

Config Config::FromArgs(int argc, wchar_t** argv) 
{
    Config c;
    auto m = parseArgs(argc, argv);
    c.processName = getVal(m, L"process", c.processName);
    c.intervalMs = toInt(getVal(m, L"interval-ms", L""), c.intervalMs);
    c.windowSize = toInt(getVal(m, L"window", L""), c.windowSize);
    c.cpuThresholdPercent = toDouble(getVal(m, L"cpu-threshold", L""), c.cpuThresholdPercent);
    c.memDeltaMB = (size_t)toInt(getVal(m, L"mem-delta-mb", L""), (int)c.memDeltaMB);
    c.ioDeltaMB = (size_t)toInt(getVal(m, L"io-delta-mb", L""), (int)c.ioDeltaMB);
    c.minAgeSec = toInt(getVal(m, L"min-age-sec", L""), c.minAgeSec);
    c.graceSinceCpuSec = toInt(getVal(m, L"grace-since-cpu-sec", L""), c.graceSinceCpuSec);
    c.logPath = getVal(m, L"log", c.logPath);
    c.detach = (getVal(m, L"detach", L"false") == L"true");
    return c;
}