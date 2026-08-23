#include "Watchdog.h"
#include "ProcessEnumerator.h"
#include "Utils.h"
#include <windows.h>
#include <algorithm> 

static unsigned long long now100ns() 
{
    FILETIME ft{}; GetSystemTimeAsFileTime(&ft);
    return filetimeToULL(ft);
}

struct ProcView {
    DWORD pid;
    double avgCpu;
    size_t workingSet;
    size_t privateBytes;
    unsigned long long ioDeltaBytes;
    double ageSec;
    double noCpuSec;
    bool hung;
};

std::vector<ProcView> Watchdog::snapshot() const 
{
    std::vector<ProcView> v;
    FILETIME now{}; GetSystemTimeAsFileTime(&now);

    for (const auto& kv : tracks_) 
    {
        const auto& tr = kv.second;
        if (tr.window.samples.empty()) continue;

        double avgCpu = tr.window.avgCpuPercent(logicalCores_);
        SIZE_T memRange = tr.window.memRangeBytes();
        auto   ioDelta = tr.window.ioDeltaBytes();
        double noCpu = 0.0;
        if (tr.lastCpuActive100ns != 0) 
        {
            noCpu = (filetimeToULL(now) - tr.lastCpuActive100ns) / 1e7;
        }

        double age = 0.0;
        if (tr.haveCreation) 
        {
            age = (double)(filetimeToULL(now) - filetimeToULL(tr.creation)) / 1e7;
            if (age < 0) age = 0;
        }

        const auto& last = tr.window.samples.back();
        ProcView pv
        {
            tr.pinfo.pid(),
            avgCpu,
            (size_t)last.workingSet,
            (size_t)last.privateBytes,
            ioDelta,
            age,
            noCpu,
            isHung(tr)
        };
        v.push_back(pv);
    }

    // sort: HUNG on top, then CPU descending
    std::sort(v.begin(), v.end(), [](const ProcView& a, const ProcView& b) {
        if (a.hung != b.hung) return a.hung > b.hung;
        return a.avgCpu > b.avgCpu;
        });
    return v;
}

Watchdog::Watchdog(const Config& cfg, Logger& log) : cfg_(cfg), log_(log) 
{
    logicalCores_ = getLogicalProcessorCount();
    log_.info(L"Starting watchdog. cores=" + std::to_wstring(logicalCores_) +
        L", interval=" + std::to_wstring(cfg_.intervalMs) + L"ms");
}

bool Watchdog::isHung(const Track& t) const 
{
    if (!t.window.full()) return false;

    double avgCpu = t.window.avgCpuPercent(logicalCores_);
    SIZE_T memRng = t.window.memRangeBytes();
    auto ioDelta = t.window.ioDeltaBytes();
    double noCpuSec = 0.0;
    if (t.lastCpuActive100ns != 0) 
    {
        noCpuSec = (now100ns() - t.lastCpuActive100ns) / 1e7; // 100nsec
    }

    // process age
    double ageSec = 0.0;
    if (t.haveCreation) 
    {
        auto now = FILETIME{};
        GetSystemTimeAsFileTime(&now);
        auto d = (double)(filetimeToULL(now) - filetimeToULL(t.creation)) / 1e7;
        ageSec = (d > 0 ? d : 0);
    }

    bool ageOk = (ageSec >= cfg_.minAgeSec);
    bool cpuOk = (avgCpu <= cfg_.cpuThresholdPercent);
    bool memOk = ((memRng / (1024.0 * 1024.0)) <= cfg_.memDeltaMB);
    bool ioOk = ((ioDelta / (1024.0 * 1024.0)) <= cfg_.ioDeltaMB);
    bool graceOk = (noCpuSec >= cfg_.graceSinceCpuSec);

    return ageOk && cpuOk && memOk && ioOk && graceOk;
}

bool Watchdog::killProcess(DWORD pid) 
{
    HANDLE h = OpenProcess(PROCESS_TERMINATE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!h) return false;
    BOOL ok = TerminateProcess(h, 1);
    CloseHandle(h);
    return ok == TRUE;
}

void Watchdog::tick() 
{
    // 1) update PID watchlist
    auto procs = ProcessEnumerator::listByName(cfg_.processName);
    std::unordered_map<DWORD, bool> seen;

    for (const auto& p : procs) 
    {
        seen[p.pid] = true;
        auto it = tracks_.find(p.pid);
        if (it == tracks_.end()) 
        {
            Track tr{ ProcessInfo(p.pid), {}, {}, false };
            tr.lastCpuActive100ns = now100ns();
            tr.window.maxSize = cfg_.windowSize;
            if (tr.pinfo.valid()) 
            {
                if (auto ct = tr.pinfo.creationTime()) 
                {
                    tr.creation = *ct; tr.haveCreation = true;
                }
                tracks_.emplace(p.pid, std::move(tr));
                log_.info(L"Track PID " + std::to_wstring(p.pid));
            }
        }
    }

    // remove disappeared
    for (auto it = tracks_.begin(); it != tracks_.end(); ) 
    {
        if (!seen.count(it->first)) 
        {
            log_.info(L"Untrack PID " + std::to_wstring(it->first));
            it = tracks_.erase(it);
        }
        else ++it;
    }

    // 2) take samples, assess condition, kill if necessary
    for (auto& kv : tracks_) 
    {
        auto& tr = kv.second;
        if (!tr.pinfo.valid()) continue;
        if (auto s = tr.pinfo.takeSample()) 
        {
            tr.window.add(*s);
            if (tr.window.samples.size() >= 2) 
            {
                const auto& b = tr.window.samples.back();
                const auto& a = tr.window.samples[tr.window.samples.size() - 2];

                // dproc — total CPU time of the process between samples
                const unsigned long long dproc = (b.kernel100ns - a.kernel100ns) + (b.user100ns - a.user100ns);

                // Timer noise cutoff threshold: ~0.5 ms CPU time
                static const unsigned long long kCpuTickThreshold100ns = 5'000'0;
                if (dproc > kCpuTickThreshold100ns) 
                {
                    tr.lastCpuActive100ns = b.wallTime100ns;
                }
                // Correction: 0.5 ms = 0.0005 s = 5e-4 s => â 100nsec: 5e-4 / 1e-7 = 5000 * 100?
                // Simple: 1 ms = 10,000 *100ns, means 0.5 ms = 5,000 *100ns:
                // those kCpuTickThreshold100ns = 5'000;

                // When in doubt, set it to 0 to react to any positive delta:
                // static const unsigned long long kCpuTickThreshold100ns = 0;

                if (dproc > 5'000ULL) 
                { // 0.5 ms CPU — sufficient activity signal
                    tr.lastCpuActive100ns = b.wallTime100ns;
                }
            }
            if (isHung(tr)) 
            {
                log_.warn(L"HUNG detected PID " + std::to_wstring(tr.pinfo.pid()) +
                    L" avgCPU=" + formatNum(tr.window.avgCpuPercent(logicalCores_), 2) + L"%" +
                    L" memDelta=" + bytesToMB((size_t)tr.window.memRangeBytes()) +
                    L" ioDelta=" + bytesToMB((size_t)tr.window.ioDeltaBytes()));
                if (killProcess(tr.pinfo.pid())) 
                {
                    log_.warn(L"KILLED PID " + std::to_wstring(tr.pinfo.pid()));
                }
                else 
                {
                    log_.error(L"TerminateProcess failed PID " + std::to_wstring(tr.pinfo.pid()));
                }
            }
        }
    }
}