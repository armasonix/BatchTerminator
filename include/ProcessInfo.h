#pragma once
#include <windows.h>
#include <psapi.h>
#include <deque>
#include <string>
#include <optional>

struct Sample 
{
    unsigned long long wallTime100ns = 0; // from GetSystemTimeAsFileTime
    unsigned long long kernel100ns = 0;
    unsigned long long user100ns = 0;
    SIZE_T workingSet = 0;
    SIZE_T privateBytes = 0;
    unsigned long long ioRead = 0;
    unsigned long long ioWrite = 0;
};

class ProcessInfo 
{
public:
    explicit ProcessInfo(DWORD pid);
    DWORD pid() const { return pid_; }
    bool valid() const { return handle_ != nullptr; }
    std::optional<FILETIME> creationTime() const;
    std::optional<Sample> takeSample() const;

private:
    DWORD pid_;
    HANDLE handle_;
};

struct StatsWindow 
{
    std::deque<Sample> samples;
    int maxSize = 6;
    void add(const Sample& s);
    bool full() const { return (int)samples.size() >= maxSize; }

    // Calculations
    double avgCpuPercent(int logicalCores) const; // 0..100 * cores
    SIZE_T memRangeBytes() const;                 // max(WS,Private) - min(...)
    unsigned long long ioDeltaBytes() const;      // total delta IO
    double secondsSinceLastCpuTick() const;       // to last active delta CPU
};