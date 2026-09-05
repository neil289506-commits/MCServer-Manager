#include "PerformanceMonitor.h"
#include <psapi.h>
#include <tlhelp32.h>

#pragma comment(lib, "psapi.lib")

PerformanceMonitor::PerformanceMonitor(QObject *parent)
    : QObject(parent)
{
}

static ULARGE_INTEGER toULarge(const FILETIME &ft)
{
    ULARGE_INTEGER v;
    v.LowPart  = ft.dwLowDateTime;
    v.HighPart = ft.dwHighDateTime;
    return v;
}

PerformanceMetrics PerformanceMonitor::getSystemMetrics()
{
    PerformanceMetrics metrics;

    // ---- 全系統記憶體（跟工作管理員「記憶體」欄一致）----
    MEMORYSTATUSEX memStatus = {0};
    memStatus.dwLength = sizeof(memStatus);
    if (GlobalMemoryStatusEx(&memStatus)) {
        metrics.ramTotalMb     = memStatus.ullTotalPhys / (1024.0 * 1024.0);
        const double availMb   = memStatus.ullAvailPhys / (1024.0 * 1024.0);
        metrics.ramUsedMb      = metrics.ramTotalMb - availMb;
        metrics.ramPercentUsed = static_cast<double>(memStatus.dwMemoryLoad); // Windows 直接提供這個百分比，跟工作管理員同一數字來源
    }

    // ---- 全系統 CPU（跟工作管理員「CPU」欄一致）----
    // GetSystemTimes 回傳的是「開機以來累積的時間」，要採兩次樣算差值
    // 才能得到目前這段時間的使用率，原理跟工作管理員內部做法相同：
    //   CPU% = 1 - (這段時間內的 idle 時間) / (這段時間的總時間)
    FILETIME idleFt, kernelFt, userFt;
    if (GetSystemTimes(&idleFt, &kernelFt, &userFt)) {
        const ULARGE_INTEGER curIdle   = toULarge(idleFt);
        const ULARGE_INTEGER curKernel = toULarge(kernelFt); // 注意：kernelTime 包含 idleTime
        const ULARGE_INTEGER curUser   = toULarge(userFt);

        if (m_hasSample) {
            const ULONGLONG idleDiff   = curIdle.QuadPart   - m_lastIdleTime.QuadPart;
            const ULONGLONG kernelDiff = curKernel.QuadPart - m_lastKernelTime.QuadPart;
            const ULONGLONG userDiff   = curUser.QuadPart   - m_lastUserTime.QuadPart;
            const ULONGLONG totalDiff  = kernelDiff + userDiff; // kernel 已含 idle，所以不用再加 idle

            if (totalDiff > 0) {
                const double busyDiff = static_cast<double>(totalDiff - idleDiff);
                metrics.cpuPercent = (busyDiff / static_cast<double>(totalDiff)) * 100.0;
                if (metrics.cpuPercent < 0.0)   metrics.cpuPercent = 0.0;
                if (metrics.cpuPercent > 100.0) metrics.cpuPercent = 100.0;
            }
        }

        m_lastIdleTime   = curIdle;
        m_lastKernelTime = curKernel;
        m_lastUserTime   = curUser;
        m_hasSample      = true;
    }

    // ---- 系統行程總數（信息性數據，非必要但工作管理員也會顯示類似資訊）----
    HANDLE hSnapshot = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (hSnapshot != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32 pe32 = {0};
        pe32.dwSize = sizeof(PROCESSENTRY32);
        int count = 0;
        if (Process32First(hSnapshot, &pe32)) {
            do { ++count; } while (Process32Next(hSnapshot, &pe32));
        }
        metrics.processCount = count;
        CloseHandle(hSnapshot);
    }

    return metrics;
}
