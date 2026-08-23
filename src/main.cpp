#include "Config.h"
#include "Logger.h"
#include "Watchdog.h"
#include "Utils.h"
#include <windows.h>
#include <csignal>
#include "ConsoleRenderer.h"
#include "InstanceLock.h"

static volatile bool g_running = true;
static const std::wstring APP_NAME = L"batchTerminator";
static const std::wstring APP_VERSION = L"0.2.1";

BOOL WINAPI ConsoleHandler(DWORD dwType)
{
    if (dwType == CTRL_C_EVENT || dwType == CTRL_CLOSE_EVENT ||
        dwType == CTRL_LOGOFF_EVENT || dwType == CTRL_SHUTDOWN_EVENT)
    {
        g_running = false;
        return TRUE;
    }
    return FALSE;
}

static void detachConsoleIfNeeded(bool detach)
{
    if (!detach) return;
    FreeConsole();
}

int wmain(int argc, wchar_t** argv)
{
    Config cfg = Config::FromArgs(argc, argv);
    // Name mutex — can generate a GUID or version so that old copies do not conflict when updating.
    // use Local\ to avoid requiring special rights.
    const std::wstring instBase = L"batchTerminator_2025_v1";
   
    // Attempt to create Global\; if it fails, the code will automatically roll back to Local\.
    InstanceLock instance(instBase, /*tryGlobal=*/true);
    if (instance.alreadyRunning()) 
    {
        fwprintf(stderr, L"Another instance of batchTerminator is already running (%s)\n", instBase.c_str());
        return 1;
    }

    Logger log(cfg.logPath);
    log.info(L"batchTerminator starting. process=" + cfg.processName);

    // Don't untie to see the UI: remove detach, or leave the flag at discretion.
    // detachConsoleIfNeeded(cfg.detach);

    // Correctly handle Ctrl+C/close
    SetConsoleCtrlHandler(ConsoleHandler, TRUE);

    Watchdog wd(cfg, log);
    ConsoleRenderer ui;

    const int uiMs = 250; // screen refresh rate
    ULONGLONG lastTick = GetTickCount64();
    ULONGLONG lastUi = GetTickCount64();
    int pulse = 0;

    while (g_running)
    {
        ULONGLONG now = GetTickCount64();

        if (now - lastTick >= (ULONGLONG)cfg.intervalMs)
        {
            wd.tick();
            lastTick = now;
        }

        if (now - lastUi >= (ULONGLONG)uiMs)
        {
            static int uiFrame = 0;

            auto snap = wd.snapshot();
            std::wstring topLine = APP_NAME + L" v" + APP_VERSION;
            std::wstring watchLine = L"Watchdog on duty...";
            ui.render(topLine, watchLine, snap, pulse);

            lastUi = now;
            uiFrame++;

            // Increase the pulsation phase every two frames
            if ((uiFrame % 2) == 0) 
            {
                pulse++;
            }
        }

        sleepMs(25);
    }

    log.info(L"batchTerminator exiting.");
    ui.finish();
    return 0;
}