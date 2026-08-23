#pragma once
#include "Config.h"
#include "Logger.h"
#include "ProcessInfo.h"
#include <unordered_map>
#include <vector>

struct ProcView;

class Watchdog 
{
public:
    std::vector<ProcView> snapshot() const;
    Watchdog(const Config& cfg, Logger& log);
    void tick();

private:
    struct Track 
    {
        ProcessInfo pinfo;
        StatsWindow window;
        FILETIME creation{};
        bool haveCreation = false;

        unsigned long long lastCpuActive100ns = 0; // the last time there was a non-zero CPU tick
    };


    bool isHung(const Track& t) const;
    bool killProcess(DWORD pid);

    const Config& cfg_;
    Logger& log_;
    std::unordered_map<DWORD, Track> tracks_;
    int logicalCores_ = 1;
};