#include "InstanceLock.h"
#include <sddl.h>   // ConvertStringSecurityDescriptorToSecurityDescriptorW
#include <iostream>

InstanceLock::InstanceLock(const std::wstring& name, bool tryGlobal) noexcept
    : mutex_(NULL), already_(false)
{
    // unique name without prefix - we will add the prefix below
    const std::wstring base = name;

    // SDDL: give full rights (GENERIC_ALL) дл€ Everyone (WD).
    // D:(A;;GA;;;WD) Ч DACL: Allow GenericAll to Everyone
    const wchar_t* sddl = L"D:(A;;GA;;;WD)";

    PSECURITY_DESCRIPTOR pSD = nullptr;
    SECURITY_ATTRIBUTES sa{};
    BOOL sd_ok = FALSE;

    if (tryGlobal) 
    {
        if (ConvertStringSecurityDescriptorToSecurityDescriptorW(sddl, SDDL_REVISION_1, &pSD, nullptr)) 
        {
            sa.nLength = sizeof(sa);
            sa.lpSecurityDescriptor = pSD;
            sa.bInheritHandle = FALSE;

            fullName_ = L"Global\\" + base;
            mutex_ = CreateMutexW(&sa, FALSE, fullName_.c_str());
            DWORD err = GetLastError();

            // free pSD (LocalFree) - CreateMutex copies/uses descriptor, frees buffer
            LocalFree(pSD);
            pSD = nullptr;

            if (!mutex_) 
            {
                // failed to create Global\ - let's try Local\ in fallback
                if (err == ERROR_ACCESS_DENIED) 
                {
                    // fallthrough to Local below
                }
                else 
                {
                    // other error code - conservatively note that the instance may already be running
                    already_ = true;
                    return;
                }
            }
            else 
            {
                // mutex created - if ERROR_ALREADY_EXISTS then another instance already existed
                if (err == ERROR_ALREADY_EXISTS) 
                {
                    already_ = true;
                }
                else 
                {
                    already_ = false;
                }
                return;
            }
        }
        else 
        {
            // failed to get SD - fallback to Local
            // (in rare environments ConvertStringSecurityDescriptorToSecurityDescriptorW may not exist)
        }
    }

    // ------- Fallback: Local\ (or if tryGlobal==false) -------
    fullName_ = L"Local\\" + base;
    mutex_ = CreateMutexW(nullptr, FALSE, fullName_.c_str());
    if (!mutex_) 
    {
        DWORD err = GetLastError();
        fwprintf(stderr, L"[InstanceLock] Create Global failed, GetLastError=%u. Fallback to Local.\n", err);
    }
    else 
    {
        DWORD err = GetLastError();
        if (err == ERROR_ALREADY_EXISTS) 
        {
            fwprintf(stderr, L"[InstanceLock] Global mutex created but already existed.\n");
        }
        else 
        {
            fwprintf(stderr, L"[InstanceLock] Global mutex created OK.\n");
        }
    }
}

bool InstanceLock::existsGlobal(const std::wstring& baseName) noexcept 
{
    std::wstring name = L"Global\\" + baseName;
    // open read only / sync, don't create new
    HANDLE h = OpenMutexW(SYNCHRONIZE, FALSE, name.c_str());
    if (h) 
    {
        CloseHandle(h);
        return true;
    }
    return false;
}

InstanceLock::~InstanceLock() 
{
    if (mutex_) 
    {
        CloseHandle(mutex_);
        mutex_ = NULL;
    }
}