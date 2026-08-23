#include "Logger.h"
#include <windows.h>
#include <fstream>
#include <sys/stat.h>

Logger::Logger(const std::wstring& path, size_t rotateBytes)
    : path_(path), rotateBytes_(rotateBytes) 
{
}

void Logger::info(const std::wstring& msg) { write(L"INFO", msg); }
void Logger::warn(const std::wstring& msg) { write(L"WARN", msg); }
void Logger::error(const std::wstring& msg) { write(L"ERROR", msg); }

void Logger::rotateIfNeeded() 
{
    struct _stat64i32 st {};
    if (_wstat(path_.c_str(), &st) == 0) {
        if (st.st_size > (long)rotateBytes_) 
        {
            std::wstring bak = path_ + L".1";
            _wremove(bak.c_str());
            _wrename(path_.c_str(), bak.c_str());
        }
    }
}

std::wstring Logger::timeNow() const 
{
    SYSTEMTIME st{}; GetLocalTime(&st);
    wchar_t buf[64];
    swprintf(buf, 64, L"%04u-%02u-%02u %02u:%02u:%02u",
        st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    return buf;
}

void Logger::write(const std::wstring& level, const std::wstring& msg) 
{
    std::lock_guard<std::mutex> lk(mtx_);
    rotateIfNeeded();
    std::wofstream f(path_, std::ios::app);
    f.imbue(std::locale("C"));
    f << L"[" << timeNow() << L"][" << level << L"] " << msg << L"\n";
}