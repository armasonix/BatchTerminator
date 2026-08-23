#include "ProcessInfo.h"
#include "Utils.h"

ProcessInfo::ProcessInfo(DWORD pid) : pid_(pid) 
{
    handle_ = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION | PROCESS_VM_READ, FALSE, pid_);
}

std::optional<FILETIME> ProcessInfo::creationTime() const 
{
    if (!handle_) return std::nullopt;
    FILETIME c{}, e{}, k{}, u{};
    if (GetProcessTimes(handle_, &c, &e, &k, &u)) return c;
    return std::nullopt;
}

std::optional<Sample> ProcessInfo::takeSample() const 
{
    if (!handle_) return std::nullopt;

    FILETIME k{}, u{}, c{}, e{};
    if (!GetProcessTimes(handle_, &c, &e, &k, &u)) return std::nullopt;

    PROCESS_MEMORY_COUNTERS_EX pmc{};
    if (!GetProcessMemoryInfo(handle_, (PROCESS_MEMORY_COUNTERS*)&pmc, sizeof(pmc)))
        return std::nullopt;

    IO_COUNTERS ioc{};
    if (!GetProcessIoCounters(handle_, &ioc)) return std::nullopt;

    FILETIME nowFT{}; GetSystemTimeAsFileTime(&nowFT);

    Sample s;
    s.wallTime100ns = filetimeToULL(nowFT);
    s.kernel100ns = filetimeToULL(k);
    s.user100ns = filetimeToULL(u);
    s.workingSet = pmc.WorkingSetSize;
    s.privateBytes = pmc.PrivateUsage;
    s.ioRead = ioc.ReadTransferCount;
    s.ioWrite = ioc.WriteTransferCount;
    return s;
}

void StatsWindow::add(const Sample& s) 
{
    samples.push_back(s);
    while ((int)samples.size() > maxSize) samples.pop_front();
}

double StatsWindow::avgCpuPercent(int logicalCores) const 
{
    if (samples.size() < 2) return 0.0;
    double sumPct = 0.0;
    int cnt = 0;
    for (size_t i = 1; i < samples.size(); ++i) 
    {
        const auto& a = samples[i - 1];
        const auto& b = samples[i];
        auto dt100ns = (double)(b.wallTime100ns - a.wallTime100ns);
        if (dt100ns <= 0) continue;
        auto dproc = (double)((b.kernel100ns - a.kernel100ns) + (b.user100ns - a.user100ns));
        double pct = (dproc / dt100ns) * 100.0 / logicalCores;
        if (pct < 0) pct = 0;
        sumPct += pct; cnt++;
    }
    return (cnt ? sumPct / cnt : 0.0);
}

SIZE_T StatsWindow::memRangeBytes() const 
{
    if (samples.empty()) return 0;
    SIZE_T minB = SIZE_MAX, maxB = 0;
    for (const auto& s : samples) 
    {
        SIZE_T v = s.privateBytes;
        if (v < minB) minB = v;
        if (v > maxB) maxB = v;
    }
    return (maxB - minB);
}

unsigned long long StatsWindow::ioDeltaBytes() const 
{
    if (samples.size() < 2) return 0;
    const auto& first = samples.front();
    const auto& last = samples.back();
    unsigned long long r = (last.ioRead > first.ioRead) ? (last.ioRead - first.ioRead) : 0;
    unsigned long long w = (last.ioWrite > first.ioWrite) ? (last.ioWrite - first.ioWrite) : 0;
    return r + w;
}

double StatsWindow::secondsSinceLastCpuTick() const 
{
    if (samples.size() < 2) return 0.0;
    // seeking from the end last couple with perceptible delta CPU
    for (size_t i = samples.size() - 1; i > 0; --i) 
    {
        const auto& a = samples[i - 1];
        const auto& b = samples[i];
        auto dt100ns = (double)(b.wallTime100ns - a.wallTime100ns);
        auto dproc = (double)((b.kernel100ns - a.kernel100ns) + (b.user100ns - a.user100ns));
        if (dt100ns > 0 && dproc > 0) 
        {
            // time between then and now
            const auto& last = samples.back();
            return (last.wallTime100ns - b.wallTime100ns) / 1e7; // 100ns s
        }
    }
    // There was no CPU activity in the entire window\entire interval
    const auto& first = samples.front();
    const auto& last = samples.back();
    return (last.wallTime100ns - first.wallTime100ns) / 1e7;
}