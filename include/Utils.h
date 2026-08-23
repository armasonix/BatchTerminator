#pragma once
#include <string>
#include <windows.h>

std::wstring toLower(const std::wstring& s);
unsigned long long filetimeToULL(const FILETIME& ft);
int getLogicalProcessorCount();
void sleepMs(int ms);
std::wstring formatNum(double v, int prec = 2);
std::wstring bytesToMB(size_t bytes);