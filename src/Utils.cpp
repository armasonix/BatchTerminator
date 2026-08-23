#include "Utils.h"
#include <algorithm>
#include <thread>
#include <sstream>
#include <iomanip>

std::wstring toLower(const std::wstring& s) 
{
    std::wstring r = s;
    std::transform(r.begin(), r.end(), r.begin(), ::towlower);
    return r;
}

unsigned long long filetimeToULL(const FILETIME& ft) 
{
    ULARGE_INTEGER ul{}; ul.LowPart = ft.dwLowDateTime; ul.HighPart = ft.dwHighDateTime;
    return ul.QuadPart;
}

int getLogicalProcessorCount() 
{
    SYSTEM_INFO si{}; GetSystemInfo(&si);
    return (int)si.dwNumberOfProcessors ? (int)si.dwNumberOfProcessors : 1;
}

void sleepMs(int ms) 
{
    std::this_thread::sleep_for(std::chrono::milliseconds(ms));
}

std::wstring formatNum(double v, int prec) 
{
    std::wostringstream os;
    os << std::fixed << std::setprecision(prec) << v;
    return os.str();
}

std::wstring bytesToMB(size_t bytes) 
{
    double mb = bytes / (1024.0 * 1024.0);
    return formatNum(mb, 2) + L"MB";
}