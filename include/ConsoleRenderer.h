#pragma once
#include <vector>
#include <string>
#include <windows.h>

struct ProcView 
{
    DWORD pid;
    double avgCpu;                       // %
    size_t workingSet;                   // bytes
    size_t privateBytes;                 // bytes
    unsigned long long ioDeltaBytes;     // bytes (window)
    double ageSec;                       // sec
    double noCpuSec;                     // sec since last CPU tick
    bool hung;                           // marked as frozen
};

class ConsoleRenderer {
public:
    ConsoleRenderer();
    void render(const std::wstring& topLine,
        const std::wstring& watchLine,
        const std::vector<ProcView>& rows,
        int pulsePhase);
    void finish(); // return console to normal mode (cursor/buffer)

    ConsoleRenderer(const ConsoleRenderer&) = delete;
    ConsoleRenderer& operator=(const ConsoleRenderer&) = delete;
    ConsoleRenderer(ConsoleRenderer&&) = delete;
    ConsoleRenderer& operator=(ConsoleRenderer&&) = delete;

private:
    void enableVT();
    std::wstring makeHeader() const;
    std::wstring makeRow(const ProcView& v) const;
    std::wstring fmtTime(double sec) const;
    std::wstring bytesToMB(size_t b) const;
    std::wstring formatNum(double v, int prec) const;
    std::wstring spinnerFrame(int phase) const;

    // handlers
    void initFrameOnce(const std::wstring& topLine, const std::wstring& watchLine, int pulsePhase);
    void moveTo(int row, int col) const;         // cursor positioning
    void printPadded(const std::wstring& s, int width); // tail stripped line

    // Drawing state
    bool inited_ = false;
    bool altbuf_ = false;
    int baseRow_ = 5;     // first row of the table (after the title + header)
    int lastRows_ = 0;    // how many lines were in the last frame
    int lineWidth_ = 120; // "safe" line width for stripping
};