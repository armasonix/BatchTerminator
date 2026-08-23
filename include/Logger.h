#pragma once
#include <string>
#include <mutex>

class Logger 
{
public:
    explicit Logger(const std::wstring& path, size_t rotateBytes = 5 * 1024 * 1024);
    void info(const std::wstring& msg);
    void warn(const std::wstring& msg);
    void error(const std::wstring& msg);

private:
    void write(const std::wstring& level, const std::wstring& msg);
    void rotateIfNeeded();
    std::wstring timeNow() const;

    std::wstring path_;
    size_t rotateBytes_;
    std::mutex mtx_;
};