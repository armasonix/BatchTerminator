#include "ConsoleRenderer.h"
#include <vector>
#include <string>
#include <sstream>
#include <iomanip>
#include <cstdio>

ConsoleRenderer::ConsoleRenderer() { enableVT(); }
static const int kPulseColors[] = { 196, 202, 226, 46, 51, 21, 201 };
static const int kPulseColorsCount = sizeof(kPulseColors) / sizeof(kPulseColors[0]);

static std::wstring colorSeq(int color256) 
{
    std::wostringstream os;
    os << L"\x1b[38;5;" << color256 << L"m";
    return os.str();
}

static std::wstring boldOn() { return L"\x1b[1m"; }
static std::wstring boldOff() { return L"\x1b[22m"; }
static const std::wstring resetAll = L"\x1b[0m";

void ConsoleRenderer::enableVT() 
{
    HANDLE h = GetStdHandle(STD_OUTPUT_HANDLE);
    if (h == INVALID_HANDLE_VALUE) return;
    DWORD mode = 0;
    if (!GetConsoleMode(h, &mode)) return;
    mode |= ENABLE_VIRTUAL_TERMINAL_PROCESSING;
    SetConsoleMode(h, mode);
}

std::wstring ConsoleRenderer::formatNum(double v, int prec) const 
{
    std::wostringstream os; os << std::fixed << std::setprecision(prec) << v; return os.str();
}
std::wstring ConsoleRenderer::bytesToMB(size_t b) const 
{
    return formatNum(b / (1024.0 * 1024.0), 2) + L" MB";
}
std::wstring ConsoleRenderer::fmtTime(double sec) const 
{
    if (sec < 0) sec = 0;
    int s = (int)(sec + 0.5);
    int h = s / 3600; s %= 3600;
    int m = s / 60;  s %= 60;
    wchar_t buf[32];
    swprintf(buf, 32, L"%02d:%02d:%02d", h, m, s);
    return buf;
}

std::wstring ConsoleRenderer::spinnerFrame(int phase) const 
{
    static const wchar_t* frames[] = { L"|", L"/", L"-", L"\\" };
    return frames[phase % 4];
}

std::wstring ConsoleRenderer::makeHeader() const 
{
    return L" PID      CPU    WS(WorkingSet)   PrivateBytes     IOdelta       Age     NoCPU   State\n"
        L"----------------------------------------------------------------------------------------";
}

std::wstring ConsoleRenderer::makeRow(const ProcView& v) const 
{
    std::wostringstream os;
    os << std::setw(6) << v.pid << L"  "
        << std::setw(5) << formatNum(v.avgCpu, 1) << L"%  "
        << std::setw(12) << bytesToMB(v.workingSet) << L"  "
        << std::setw(12) << bytesToMB(v.privateBytes) << L"  "
        << std::setw(10) << bytesToMB((size_t)v.ioDeltaBytes) << L"  "
        << std::setw(8) << fmtTime(v.ageSec) << L"  "
        << std::setw(7) << fmtTime(v.noCpuSec) << L"  "
        << (v.hung ? L"\x1b[31mHUNG\x1b[0m" : L"\x1b[32mOK\x1b[0m");
    return os.str();
}

void ConsoleRenderer::moveTo(int row, int col) const 
{
    std::wostringstream os;
    os << L"\x1b[" << row << L";" << col << L"H";
    fputws(os.str().c_str(), stdout);
}

void ConsoleRenderer::printPadded(const std::wstring& s, int width) 
{
    std::wstring out = s;
    if ((int)out.size() < width) out.append(width - (int)out.size(), L' ');
    fputws(out.c_str(), stdout);
}

void ConsoleRenderer::initFrameOnce(const std::wstring& topLine, const std::wstring& watchLine, int pulsePhase) 
{
    if (inited_) return;

    // alt buffer + hide cursor
    fputws(L"\x1b[?1049h", stdout);
    altbuf_ = true;
    fputws(L"\x1b[?25l", stdout);

    // one full cleanup on initialization
    fputws(L"\x1b[2J\x1b[H", stdout);

    // Top line: name and version (line 1) - no pulsing
    moveTo(1, 1);
    printPadded(topLine, lineWidth_);

    // 2) Watch line: Watchdog on duty (line 2) - the style will be updated on every frame
    int color = kPulseColors[pulsePhase % kPulseColorsCount];
    std::wstring colorStart = colorSeq(color);
    bool bold = (pulsePhase % 6) < 3;
    std::wstring start = colorStart + (bold ? boldOn() : L"");
    std::wstring end = resetAll; // reset color/boldness after line

    auto left = spinnerFrame(pulsePhase);
    auto right = spinnerFrame(pulsePhase);
    moveTo(2, 1);
    printPadded(left + L" " + start + watchLine + end + L" " + right, lineWidth_);

    // Blank line (3)
    moveTo(3, 1);
    printPadded(L"", lineWidth_);

    // Header (4)
    moveTo(4, 1);
    printPadded(makeHeader(), lineWidth_);

    fflush(stdout);
    inited_ = true;
}

void ConsoleRenderer::render(const std::wstring& topLine, const std::wstring& watchLine,
    const std::vector<ProcView>& rows, int pulsePhase) 
{
    initFrameOnce(topLine, watchLine, pulsePhase);

    // Update only watch line (row 2) with pulsing
    {
        int color = kPulseColors[pulsePhase % kPulseColorsCount];
        std::wstring colorStart = colorSeq(color);
        bool bold = (pulsePhase % 6) < 3;
        std::wstring start = colorStart + (bold ? boldOn() : L"");
        std::wstring end = resetAll;

        auto left = spinnerFrame(pulsePhase);
        auto right = spinnerFrame(pulsePhase);
        moveTo(2, 1);
        printPadded(left + L" " + start + watchLine + end + L" " + right, lineWidth_);
    }

    // Update data rows starting from baseRow_ (5)
    int i = 0;
    for (const auto& r : rows) 
    {
        moveTo(baseRow_ + i, 1);
        printPadded(makeRow(r), lineWidth_);
        ++i;
    }

    // Clear tail if fewer rows than before
    for (int k = i; k < lastRows_; ++k) 
    {
        moveTo(baseRow_ + k, 1);
        printPadded(L"", lineWidth_);
    }

    lastRows_ = i;
    fflush(stdout);
}

void ConsoleRenderer::finish() 
{
    fputws(L"\x1b[?25h", stdout);
    if (altbuf_) 
    {
        fputws(L"\x1b[?1049l", stdout);
        altbuf_ = false;
    }
    fflush(stdout);
}