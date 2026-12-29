#ifndef WIFI_CORE_H
#define WIFI_CORE_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>

#define WG_MAX_NAME 260
#define WG_MAX_RULES 128

typedef struct WifiStatus {
    BOOL hasWifiAdapter;
    BOOL radioOff;
    BOOL connected;
    BOOL locationDenied;
    WCHAR ssid[128];
    WCHAR altName[128];
} WifiStatus;

typedef struct WifiScanItem {
    WCHAR ssid[128];
    ULONG signalQuality; /* 0..100 */
    BOOL isConnected;
    BOOL isSaved;
    BOOL isInRange;      /* TRUE if currently scanned/visible in range */
    BOOL isSecured;
} WifiScanItem;

typedef struct WifiScanList {
    WifiScanItem items[WG_MAX_RULES];
    int count;
    int inRangeCount;
    BOOL wlanServiceActive;
    BOOL hasWifiAdapter;
    BOOL radioOff;
    BOOL locationDenied;
} WifiScanList;

typedef struct NameList {
    WCHAR items[WG_MAX_RULES][WG_MAX_NAME];
    int count;
} NameList;

typedef struct ProcessItem {
    WCHAR name[WG_MAX_NAME];
    WCHAR exePath[MAX_PATH];
} ProcessItem;

typedef struct ProcessList {
    ProcessItem items[WG_MAX_RULES];
    int count;
} ProcessList;

/* Dynamic init / shutdown */
void WifiCoreInit(void);
void WifiCoreShutdown(void);

/* Test-only mock SSID override (active only when --mock-ssid is passed) */
void WifiSetMockSsid(const WCHAR *ssid);
BOOL WifiIsMockMode(void);

/* Event watch for instant wake on Wi-Fi / IP interface changes */
void WifiStartEventWatch(HANDLE hWakeEvent);
void WifiStopEventWatch(void);

/* Register/unregister UI window to receive PostMessageW(hWnd, msg, acmCode, 0)
 * when Windows finishes a Wi-Fi scan (scan_complete / scan_fail / scan_list_refresh). */
void WifiSetScanNotifyWindow(HWND hWnd, UINT msg);

/* Trigger an active asynchronous Windows Wi-Fi scan (WlanScan) on all WLAN interfaces. */
BOOL WifiTriggerScan(void);

/* Query Windows's built-in Wi-Fi available/scanned network list (WlanGetAvailableNetworkList).
 * By default (includeOfflineSaved == FALSE), returns ONLY currently scanned nearby Wi-Fi networks. */
void WifiGetScannedNetworks(BOOL includeOfflineSaved, WifiScanList *out);

/* Query current Wi-Fi state (WLAN API + INetworkListManager fallback) */
void WifiQueryCurrent(WifiStatus *out);

/* Match a configured Wi-Fi SSID against queried status */
BOOL WifiMatchesRule(const WifiStatus *st, const WCHAR *ruleSsid);

/* List current and known/saved Wi-Fi network names (for picker dialog) */
void WifiListKnownNames(NameList *out);

/* Immediately turn off Windows Wi-Fi switch (WinRT Radio API + WLAN API) */
BOOL WifiTurnOffSwitch(WCHAR *outDetail, size_t cchDetail);

/* Scan running processes against configured app rules.
 * Returns count of matched rules, fills summary e.g. "notepad.exe (PID: 4120)". */
int ProcessScanConfigured(const WCHAR apps[][WG_MAX_NAME], int appCount,
                          WCHAR *outSummary, size_t cchSummary);

/* Terminate ALL running instances matching configured blocked app rules.
 * Returns total matched process instances (killed + failed). */
int ProcessTerminateConfigured(const WCHAR apps[][WG_MAX_NAME], int appCount,
                               WCHAR *outSummary, size_t cchSummary,
                               int *outKilledCount, int *outFailedCount);

/* List unique running executables for picker dialog */
void ProcessListRunningExes(BOOL includeSystem, NameList *out);

/* List unique running executables along with their full image paths (for icon extraction) */
void ProcessListRunningWithPaths(BOOL includeSystem, ProcessList *out);

/* Resolve full .exe path for a configured app name (full path / running process / App Paths / PATH) */
BOOL ProcessResolveExePath(const WCHAR *appRule, WCHAR *outPath, size_t cchOut);

/* Run API self-diagnostics and write UTF-8 report to reportPath */
int WifiRunSelfTest(const WCHAR *reportPath);

/* Utility: extract basename from path or return input */
const WCHAR *PathBaseNameW(const WCHAR *path);

/* Utility: trim leading/trailing ASCII/Unicode whitespace in place */
void TrimInPlaceW(WCHAR *s);

#endif /* WIFI_CORE_H */
