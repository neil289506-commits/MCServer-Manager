#include "PerformanceMonitor.h"
#include <psapi.h>
#include <tlhelp32.h>

#include <QHash>

#pragma comment(lib, "psapi.lib")

PerformanceMonitor::PerformanceMonitor(QObject *parent)
    : QObject(parent)
{
}

// 把 FILETIME（100 奈秒為單位）轉成 ULARGE_INTEGER 方便做算術運算
static ULARGE_INTEGER toULarge(const FILETIME &ft)
{
    ULARGE_INTEGER v;
    v.LowPart  = ft.dwLowDateTime;
    v.HighPart = ft.dwHighDateTime;
    return v;
}

PerformanceMetrics PerformanceMonitor::getMetrics(qint64 processId, double ramLimitMb)
{
    PerformanceMetrics metrics;

    HANDLE hProcess = OpenProcess(PROCESS_QUERY_INFORMATION | PROCESS_VM_READ, FALSE, (DWORD)processId);
    if (!hProcess) return metrics;

    // ---- 記憶體使用 ----
    PROCESS_MEMORY_COUNTERS pmc = {0};
    if (GetProcessMemoryInfo(hProcess, &pmc, sizeof(pmc))) {
        metrics.ramUsageMb = pmc.WorkingSetSize / (1024.0 * 1024.0);
    }

    // 相對於 -Xmx 上限計算百分比，而不是系統總記憶體，
    // 這樣「已用 / 上限」的比例對使用者才有實際意義。
    metrics.ramLimitMb = ramLimitMb;
    if (ramLimitMb > 0.0) {
        metrics.ramPercentUsed = (100.0 * metrics.ramUsageMb) / ramLimitMb;
        if (metrics.ramPercentUsed > 100.0) metrics.ramPercentUsed = 100.0; // Working Set 短暫超過 Xmx 時夾住顯示
    }

    // ---- CPU 使用率 ----
    // Windows 沒有「單次呼叫就拿到目前 CPU%」的 API，必須採樣兩次取差值：
    //   CPU% = (這段時間內行程用掉的 CPU 時間) / (這段時間的實際牆鐘時間) / 核心數 * 100
    // 第一次呼叫（沒有前一筆採樣）沒辦法算差值，回傳 0，從第二次呼叫開始才有數字，
    // 這是所有效能監控工具（包括工作管理員）的通用做法，不是 bug。
    FILETIME creationTime, exitTime, kernelTime, userTime;
    if (GetProcessTimes(hProcess, &creationTime, &exitTime, &kernelTime, &userTime)) {
        const ULARGE_INTEGER curKernel = toULarge(kernelTime);
        const ULARGE_INTEGER curUser   = toULarge(userTime);

        FILETIME sysNowFt;
        GetSystemTimeAsFileTime(&sysNowFt);
        const ULARGE_INTEGER curSampleTime = toULarge(sysNowFt);

        CpuSample &sample = m_cpuSamples[processId];
        if (sample.hasSample) {
            const ULONGLONG kernelDiff = curKernel.QuadPart - sample.lastKernelTime.QuadPart;
            const ULONGLONG userDiff   = curUser.QuadPart   - sample.lastUserTime.QuadPart;
            const ULONGLONG wallDiff   = curSampleTime.QuadPart - sample.lastSampleTime.QuadPart;

            if (wallDiff > 0) {
                SYSTEM_INFO sysInfo;
                GetSystemInfo(&sysInfo);
                const int coreCount = static_cast<int>(sysInfo.dwNumberOfProcessors) > 0
                                       ? sysInfo.dwNumberOfProcessors : 1;

                const double cpuTimeDiff = static_cast<double>(kernelDiff + userDiff);
                metrics.cpuPercent = (cpuTimeDiff / static_cast<double>(wallDiff)) * 100.0 / coreCount;
                if (metrics.cpuPercent < 0.0)   metrics.cpuPercent = 0.0;
                if (metrics.cpuPercent > 100.0) metrics.cpuPercent = 100.0;
            }
        }

        sample.lastKernelTime = curKernel;
        sample.lastUserTime   = curUser;
        sample.lastSampleTime = curSampleTime;
        sample.hasSample      = true;
    }

    // ---- 執行緒數 ----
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
