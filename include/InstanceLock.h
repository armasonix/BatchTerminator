#pragma once
#include <windows.h>
#include <string>

class InstanceLock {
public:
    static bool existsGlobal(const std::wstring& baseName) noexcept;
    // name — a unique name, for example: L"batchTerminator_2025_v1"
    // tryGlobal — if true, will first try to create Global\ mutex, then Local\ on error.
    explicit InstanceLock(const std::wstring& name, bool tryGlobal = true) noexcept;
    ~InstanceLock();

    bool alreadyRunning() const noexcept { return already_; }
    // cannot be copied
    InstanceLock(const InstanceLock&) = delete;
    InstanceLock& operator=(const InstanceLock&) = delete;

private:
    HANDLE mutex_;
    bool already_;
    std::wstring fullName_;
};