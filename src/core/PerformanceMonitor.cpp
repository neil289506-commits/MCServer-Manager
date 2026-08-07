#include "PerformanceMonitor.h"
#include <windows.h>
#include <psapi.h>
#include <tlhelp32.h>

#pragma comment(lib, "psapi.lib")

PerformanceMonitor::PerformanceMonitor(QObject *parent)
    : QObject(parent)
{
}

PerformanceMetrics PerformanceMonitor::getMetrics(qint64 processId)
{
    PerformanceMetrics metrics;

    HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, (DWORD)processId);
    if (!hProcess) return metrics;

    // 記憶體使用
    PROCESS_MEMORY_COUNTERS pmc = {0};
    if (GetProcessMemoryInfo(hProcess, &pmc, sizeof(pmc))) {
        metrics.ramUsageMb = pmc.WorkingSetSize / (1024.0 * 1024.0);
    }

    // 系統記憶體總量
    MEMORYSTATUSEX memStatus = {0};
    memStatus.dwLength = sizeof(memStatus);
    if (GlobalMemoryStatusEx(&memStatus)) {
        metrics.ramTotalMb = memStatus.ullTotalPhys / (1024.0 * 1024.0);
        metrics.ramPercentUsed = (100.0 * metrics.ramUsageMb) / metrics.ramTotalMb;
    }

    // 執行緒數
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (hSnapshot != INVALID_HANDLE_VALUE) {
        THREADENTRY32 te32 = {0};
        te32.dwSize = sizeof(THREADENTRY32);
        if (Thread32First(hSnapshot, &te32)) {
            int threadCount = 0;
            do {
                if (te32.th32OwnerProcessID == (DWORD)processId) {
                    threadCount++;
                }
            } while (Thread32Next(hSnapshot, &te32));
            metrics.threadCount = threadCount;
        }
        CloseHandle(hSnapshot);
    }

    CloseHandle(hProcess);
    return metrics;
}

double PerformanceMonitor::getSystemRamUsagePercent() const
{
    MEMORYSTATUSEX memStatus = {0};
    memStatus.dwLength = sizeof(memStatus);
    if (GlobalMemoryStatusEx(&memStatus)) {
        return static_cast<double>(memStatus.dwMemoryLoad);
    }
    return 0.0;
}
