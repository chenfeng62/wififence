#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include <shlobj.h>
#include <process.h>
#include <wchar.h>
#include <stdio.h>
#include <stdlib.h>

#include "resource.h"
#include "wifi_core.h"

#ifndef EM_SETCUEBANNER
#define EM_SETCUEBANNER 0x1501
#endif

/* Custom messages */
#define WM_APP_TRAY          (WM_APP + 1)
#define WM_APP_TRIGGER_ALERT (WM_APP + 2)
#define WM_APP_STATUS_UPDATE (WM_APP + 3)
#define WM_APP_SHOW_WINDOW   (WM_APP + 4)
#define WM_APP_SCAN_DONE     (WM_APP + 10)
#define IDT_PICK_SCAN_POLL   1

/* Tray menu IDs */
#define IDM_TRAY_OPEN   4001
#define IDM_TRAY_TOGGLE 4002
#define IDM_TRAY_EXIT   4003

/* Main window control IDs */
#define IDC_STATUS_LABEL   1001
#define IDC_BTN_TOGGLE     1002
#define IDC_LIST_WIFI      1010
#define IDC_EDIT_WIFI      1011
#define IDC_BTN_WIFI_ADD   1012
#define IDC_BTN_WIFI_PICK  1013
#define IDC_BTN_WIFI_DEL   1014
#define IDC_LIST_APP       1020
#define IDC_EDIT_APP       1021
#define IDC_BTN_APP_ADD    1022
#define IDC_BTN_APP_PICK   1023
#define IDC_BTN_APP_BROWSE 1024
#define IDC_BTN_APP_DEL    1025
#define IDC_CHK_AUTOSTART  1030
#define IDC_CHK_CLOSE_TRAY 1031
#define IDC_BTN_HIDE_TRAY   1032
#define IDC_BTN_EXIT        1033
#define IDC_COMBO_MODE      1040
#define IDC_COMBO_THEME     1041
#define IDC_BTN_CFG_IMPORT  1042
#define IDC_BTN_CFG_EXPORT  1043
#define IDC_BTN_CFG_PATH    1044
#define IDC_BTN_TAB_WIFIOFF 1045
#define IDC_BTN_TAB_BLOCK   1046
#define IDC_LABEL_CFG_PATH  1047

/* Alert window control IDs */
#define IDC_ALERT_TITLE  2001
#define IDC_ALERT_NET    2002
#define IDC_ALERT_APP    2003
#define IDC_ALERT_ACTION 2004
#define IDC_ALERT_TIME   2005
#define IDC_ALERT_OPEN   2006
#define IDC_ALERT_OK     2007

/* Picker dialog control IDs */
#define IDC_PICK_LIST   3001
#define IDC_PICK_SYSCHK 3002
#define IDC_PICK_HINT   3003
#define IDC_PICK_ADD    3004
#define IDC_PICK_CANCEL 3005
#define IDC_PICK_RESCAN       3006
#define IDC_PICK_LOC_BTN      3007
#define IDC_PICK_SEARCH       3008
#define IDC_PICK_SEARCH_CLEAR 3009
#define IDC_PICK_CLEAR_SEL    3010

static const WCHAR *kMainClass   = L"WifiFenceMainWnd";
static const WCHAR *kAlertClass  = L"WifiFenceAlertWnd";
static const WCHAR *kPickerClass = L"WifiFencePickerWnd";
static const WCHAR *kRunRegKey   = L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const WCHAR *kRunRegName  = L"wififence";
static const WCHAR *kAppRegKey   = L"Software\\wififence";
static const WCHAR *kCfgPathVal  = L"ConfigPath";
static const WCHAR *kMutexName   = L"Local\\wififence_SingleInstance_v1";

#define MODE_WIFI_OFF  0
#define MODE_BLOCK_APP 1
#define MODE_BOTH      2

#define THEME_SYSTEM   0
#define THEME_LIGHT    1
#define THEME_DARK     2

typedef struct AppConfig {
    BOOL enabled;
    BOOL minimizeToTray;
    int mode;
    int theme;
    WCHAR wifiList[WG_MAX_RULES][WG_MAX_NAME];
    int wifiCount;
    WCHAR appList[WG_MAX_RULES][WG_MAX_NAME];
    int appCount;
    WCHAR blockAppList[WG_MAX_RULES][WG_MAX_NAME];
    int blockAppCount;
} AppConfig;

typedef struct ThemeColors {
    COLORREF bg;
    COLORREF card;
    COLORREF border;
    COLORREF inputBg;
    COLORREF textPrimary;
    COLORREF textSecondary;
    COLORREF textMuted;
    COLORREF alertRed;
    COLORREF actionTeal;
} ThemeColors;

typedef struct AlertPayload {
    WCHAR ssid[128];
    WCHAR matchedApps[512];
    WCHAR actionResult[160];
    WCHAR timestamp[40];
} AlertPayload;

typedef struct StatusSnapshot {
    BOOL enabled;
    WifiStatus wifi;
    BOOL matchedRule;
} StatusSnapshot;

/* Globals */
static HINSTANCE g_hInst = NULL;
static HWND g_hMainWnd = NULL;
static HWND g_hAlertWnd = NULL;
static UINT g_uTaskbarCreated = 0;
static HICON g_hIconBig = NULL;
static HICON g_hIconSmall = NULL;
static HFONT g_hFontBody = NULL;
static HFONT g_hFontBold = NULL;
static HFONT g_hFontTitle = NULL;
static HBRUSH g_hBrushBg = NULL;
static HBRUSH g_hBrushCard = NULL;
static HBRUSH g_hBrushInput = NULL;
static HBRUSH g_hBrushAlertBar = NULL;
static BOOL g_isDark = FALSE;
static ThemeColors g_th;

static int g_dpi = 96;
static WCHAR g_configPath[MAX_PATH] = {0};
static WCHAR g_selfExeName[MAX_PATH] = {0};
static BOOL g_customConfig = FALSE;
static int g_activeAppTab = 0; /* 0 = 关 Wi-Fi 名单, 1 = 禁运行名单 */

static CRITICAL_SECTION g_cfgCs;
static AppConfig g_cfg;
static BOOL g_trayAdded = FALSE;
static BOOL g_exiting = FALSE;

static HANDLE g_hWakeEvent = NULL;
static HANDLE g_hStopEvent = NULL;
static HANDLE g_hWorkerThread = NULL;
static volatile LONG g_stopFlag = 0;

/* Main window app icon cache (in .bss, zero bytes on disk) */
typedef struct AppIconCacheEntry {
    WCHAR name[WG_MAX_NAME];
    WCHAR path[MAX_PATH];
    int imgIdx;
} AppIconCacheEntry;

static HIMAGELIST g_hAppImgList = NULL;
static AppIconCacheEntry g_appIconCache[WG_MAX_RULES];
static int g_appIconCacheCount = 0;

/* Main controls */
static HWND g_hStatusLabel, g_hBtnToggle;
static HWND g_hComboMode, g_hComboTheme;
static HWND g_hBtnTabWifiOff, g_hBtnTabBlock;
static HWND g_hListWifi, g_hEditWifi;
static HWND g_hListApp, g_hEditApp;
static HWND g_hLabelCfgPath;
static HWND g_hChkAutoStart, g_hChkCloseTray;
static WNDPROC g_origEditProcWifi = NULL;
static WNDPROC g_origEditProcApp = NULL;

/* --------------------------------------------------------------------------
 * Theme engine (Light / Dark / Follow System) - dynamic dwmapi/uxtheme
 * -------------------------------------------------------------------------- */
typedef HRESULT (WINAPI *PFN_DwmSetWindowAttribute)(HWND, DWORD, LPCVOID, DWORD);
typedef HRESULT (WINAPI *PFN_SetWindowTheme)(HWND, LPCWSTR, LPCWSTR);

static BOOL IsSystemDarkMode(void) {
    HKEY hKey = NULL;
    if (RegOpenKeyExW(HKEY_CURRENT_USER,
                      L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
                      0, KEY_READ, &hKey) != ERROR_SUCCESS) {
        return FALSE;
    }
    DWORD val = 1;
    DWORD sz = sizeof(val);
    DWORD type = 0;
    BOOL isDark = (RegQueryValueExW(hKey, L"AppsUseLightTheme", NULL, &type,
                                    (LPBYTE)&val, &sz) == ERROR_SUCCESS &&
                   type == REG_DWORD && val == 0);
    RegCloseKey(hKey);
    return isDark;
}

static void ApplyWindowDarkTitleBar(HWND hWnd, BOOL dark) {
    if (!hWnd) return;
    HMODULE hDwm = LoadLibraryW(L"dwmapi.dll");
    if (!hDwm) return;
    PFN_DwmSetWindowAttribute fn = (PFN_DwmSetWindowAttribute)(void *)
        GetProcAddress(hDwm, "DwmSetWindowAttribute");
    if (fn) {
        BOOL val = dark ? TRUE : FALSE;
        if (FAILED(fn(hWnd, 20 /* DWMWA_USE_IMMERSIVE_DARK_MODE */, &val, sizeof(val)))) {
            fn(hWnd, 19, &val, sizeof(val));
        }
    }
    FreeLibrary(hDwm);
}

static void ApplyControlTheme(HWND hCtl, LPCWSTR subApp, LPCWSTR subId) {
    if (!hCtl) return;
    static HMODULE hUx = NULL;
    static PFN_SetWindowTheme fn = NULL;
    static BOOL tried = FALSE;
    if (!tried) {
        tried = TRUE;
        hUx = LoadLibraryW(L"uxtheme.dll");
        if (hUx) fn = (PFN_SetWindowTheme)(void *)GetProcAddress(hUx, "SetWindowTheme");
    }
    if (fn) fn(hCtl, subApp, subId);
}

static void RefreshThemePalette(int themeSetting) {
    g_isDark = (themeSetting == THEME_DARK) ||
               (themeSetting == THEME_SYSTEM && IsSystemDarkMode());
    if (g_isDark) {
        g_th.bg            = RGB(28, 32, 38);
        g_th.card          = RGB(38, 43, 51);
        g_th.border        = RGB(64, 72, 84);
        g_th.inputBg       = RGB(32, 36, 44);
        g_th.textPrimary   = RGB(236, 240, 246);
        g_th.textSecondary = RGB(196, 204, 216);
        g_th.textMuted     = RGB(140, 150, 166);
        g_th.alertRed      = RGB(248, 113, 113);
        g_th.actionTeal    = RGB(45, 212, 191);
    } else {
        g_th.bg            = RGB(246, 248, 251);
        g_th.card          = RGB(255, 255, 255);
        g_th.border        = RGB(220, 227, 236);
        g_th.inputBg       = RGB(255, 255, 255);
        g_th.textPrimary   = RGB(15, 23, 42);
        g_th.textSecondary = RGB(51, 65, 85);
        g_th.textMuted     = RGB(100, 116, 139);
        g_th.alertRed      = RGB(185, 28, 28);
        g_th.actionTeal    = RGB(15, 118, 110);
    }
    if (g_hBrushBg) DeleteObject(g_hBrushBg);
    if (g_hBrushCard) DeleteObject(g_hBrushCard);
    if (g_hBrushInput) DeleteObject(g_hBrushInput);
    if (g_hBrushAlertBar) DeleteObject(g_hBrushAlertBar);
    g_hBrushBg = CreateSolidBrush(g_th.bg);
    g_hBrushCard = CreateSolidBrush(g_th.card);
    g_hBrushInput = CreateSolidBrush(g_th.inputBg);
    g_hBrushAlertBar = CreateSolidBrush(g_isDark ? RGB(239, 68, 68) : RGB(220, 38, 38));
}

static BOOL CALLBACK ThemeChildProc(HWND hChild, LPARAM lParam) {
    (void)lParam;
    WCHAR cls[64] = {0};
    GetClassNameW(hChild, cls, _countof(cls));
    if (_wcsicmp(cls, L"SysListView32") == 0) {
        ApplyControlTheme(hChild, g_isDark ? L"DarkMode_Explorer" : L"Explorer", NULL);
        ListView_SetBkColor(hChild, g_th.inputBg);
        ListView_SetTextBkColor(hChild, g_th.inputBg);
        ListView_SetTextColor(hChild, g_th.textPrimary);
    } else if (_wcsicmp(cls, L"ComboBox") == 0) {
        ApplyControlTheme(hChild, g_isDark ? L"DarkMode_CFD" : L"CFD", NULL);
    } else if (_wcsicmp(cls, L"Button") == 0) {
        LONG st = GetWindowLongW(hChild, GWL_STYLE) & BS_TYPEMASK;
        if (st == BS_AUTOCHECKBOX || st == BS_CHECKBOX || st == BS_3STATE || st == BS_AUTO3STATE) {
            /* Disabling theme on checkbox in dark mode lets WM_CTLCOLORSTATIC render light text */
            ApplyControlTheme(hChild, g_isDark ? L"" : NULL, g_isDark ? L"" : NULL);
        } else {
            ApplyControlTheme(hChild, g_isDark ? L"DarkMode_Explorer" : L"Explorer", NULL);
        }
    } else if (_wcsicmp(cls, L"Edit") == 0 || _wcsicmp(cls, L"ListBox") == 0) {
        ApplyControlTheme(hChild, g_isDark ? L"DarkMode_Explorer" : L"Explorer", NULL);
    }
    return TRUE;
}

static void ApplyThemeToWindow(HWND hWnd) {
    if (!hWnd || !IsWindow(hWnd)) return;
    ApplyWindowDarkTitleBar(hWnd, g_isDark);
    EnumChildWindows(hWnd, ThemeChildProc, 0);
    RedrawWindow(hWnd, NULL, NULL, RDW_INVALIDATE | RDW_ERASE | RDW_ALLCHILDREN | RDW_UPDATENOW);
}

static void ApplyAppTheme(void) {
    EnterCriticalSection(&g_cfgCs);
    int themeSetting = g_cfg.theme;
    LeaveCriticalSection(&g_cfgCs);
    RefreshThemePalette(themeSetting);
    if (g_hMainWnd && IsWindow(g_hMainWnd)) ApplyThemeToWindow(g_hMainWnd);
    if (g_hAlertWnd && IsWindow(g_hAlertWnd)) ApplyThemeToWindow(g_hAlertWnd);
}

/* Dynamic DPI lookup for broad Windows 10/11 compatibility */
typedef UINT (WINAPI *PFN_GetDpiForSystem)(void);
typedef UINT (WINAPI *PFN_GetDpiForWindow)(HWND);
static UINT GetCurrentDpi(HWND hWnd) {
    HMODULE hUser = GetModuleHandleW(L"user32.dll");
    if (hUser) {
        if (hWnd) {
            PFN_GetDpiForWindow fn = (PFN_GetDpiForWindow)(void *)GetProcAddress(hUser, "GetDpiForWindow");
            if (fn) {
                UINT d = fn(hWnd);
                if (d >= 96 && d <= 480) return d;
            }
        }
        PFN_GetDpiForSystem fnSys = (PFN_GetDpiForSystem)(void *)GetProcAddress(hUser, "GetDpiForSystem");
        if (fnSys) {
            UINT d = fnSys();
            if (d >= 96 && d <= 480) return d;
        }
    }
    HDC hdc = GetDC(NULL);
    int d = hdc ? GetDeviceCaps(hdc, LOGPIXELSY) : 96;
    if (hdc) ReleaseDC(NULL, hdc);
    return (d >= 96 && d <= 480) ? (UINT)d : 96;
}

static int S(int px) {
    return MulDiv(px, g_dpi, 96);
}

static void CreateUiFonts(void) {
    if (g_hFontBody) DeleteObject(g_hFontBody);
    if (g_hFontBold) DeleteObject(g_hFontBold);
    if (g_hFontTitle) DeleteObject(g_hFontTitle);

    g_hFontBody = CreateFontW(-MulDiv(9, g_dpi, 72), 0, 0, 0, FW_NORMAL, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei UI");
    g_hFontBold = CreateFontW(-MulDiv(9, g_dpi, 72), 0, 0, 0, FW_SEMIBOLD, FALSE, FALSE, FALSE,
                              DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                              CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei UI");
    g_hFontTitle = CreateFontW(-MulDiv(12, g_dpi, 72), 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE,
                               DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
                               CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei UI");
}

/* --------------------------------------------------------------------------
 * Config persistence (UTF-8 line format + Import/Export + Custom Path)
 * -------------------------------------------------------------------------- */
static void EnsureParentDirExists(const WCHAR *filePath) {
    if (!filePath || !filePath[0]) return;
    WCHAR dir[MAX_PATH];
    wcsncpy(dir, filePath, MAX_PATH - 1);
    dir[MAX_PATH - 1] = L'\0';
    WCHAR *slash = wcsrchr(dir, L'\\');
    if (!slash) return;
    *slash = L'\0';
    if (!dir[0]) return;
    /* Create intermediate directories top-down */
    for (WCHAR *p = dir; *p; p++) {
        if (*p == L'\\' && p > dir + 2) {
            *p = L'\0';
            CreateDirectoryW(dir, NULL);
            *p = L'\\';
        }
    }
    CreateDirectoryW(dir, NULL);
}

static BOOL ReadRegCustomConfigPath(WCHAR *outPath, size_t cchOut) {
    HKEY hKey = NULL;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kAppRegKey, 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
        return FALSE;
    }
    DWORD sz = (DWORD)(cchOut * sizeof(WCHAR));
    DWORD type = 0;
    BOOL ok = (RegQueryValueExW(hKey, kCfgPathVal, NULL, &type, (LPBYTE)outPath, &sz) == ERROR_SUCCESS &&
               type == REG_SZ && outPath[0] != L'\0');
    RegCloseKey(hKey);
    return ok;
}

static void WriteRegCustomConfigPath(const WCHAR *path) {
    HKEY hKey = NULL;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kAppRegKey, 0, NULL, 0,
                        KEY_SET_VALUE, NULL, &hKey, NULL) != ERROR_SUCCESS) {
        return;
    }
    if (path && path[0]) {
        RegSetValueExW(hKey, kCfgPathVal, 0, REG_SZ,
                       (const BYTE *)path, (DWORD)((wcslen(path) + 1) * sizeof(WCHAR)));
    } else {
        RegDeleteValueW(hKey, kCfgPathVal);
    }
    RegCloseKey(hKey);
}

static void ResolveDefaultConfigPath(void) {
    if (g_configPath[0]) return;
    WCHAR regPath[MAX_PATH] = {0};
    if (ReadRegCustomConfigPath(regPath, MAX_PATH)) {
        wcscpy(g_configPath, regPath);
        EnsureParentDirExists(g_configPath);
        return;
    }
    WCHAR exePath[MAX_PATH] = {0};
    GetModuleFileNameW(NULL, exePath, MAX_PATH);
    WCHAR dir[MAX_PATH] = {0};
    wcscpy(dir, exePath);
    WCHAR *slash = wcsrchr(dir, L'\\');
    if (slash) {
        *slash = L'\0';
        WCHAR portable[MAX_PATH];
        _snwprintf(portable, MAX_PATH, L"%s\\wififence.cfg", dir);
        portable[MAX_PATH - 1] = L'\0';
        if (GetFileAttributesW(portable) != INVALID_FILE_ATTRIBUTES) {
            wcscpy(g_configPath, portable);
            return;
        }
    }
    WCHAR appData[MAX_PATH] = {0};
    if (SUCCEEDED(SHGetFolderPathW(NULL, CSIDL_APPDATA, NULL, 0, appData))) {
        WCHAR subDir[MAX_PATH];
        _snwprintf(subDir, MAX_PATH, L"%s\\wififence", appData);
        subDir[MAX_PATH - 1] = L'\0';
        CreateDirectoryW(subDir, NULL);
        _snwprintf(g_configPath, MAX_PATH, L"%s\\config.cfg", subDir);
        g_configPath[MAX_PATH - 1] = L'\0';
    } else {
        wcscpy(g_configPath, L"wififence.cfg");
    }
}

static BOOL ConfigAddWifiToCfg(AppConfig *cfg, const WCHAR *ssidRaw) {
    WCHAR s[WG_MAX_NAME];
    wcsncpy(s, ssidRaw, WG_MAX_NAME - 1);
    s[WG_MAX_NAME - 1] = L'\0';
    TrimInPlaceW(s);
    if (!s[0] || cfg->wifiCount >= WG_MAX_RULES) return FALSE;
    for (int i = 0; i < cfg->wifiCount; i++) {
        if (_wcsicmp(cfg->wifiList[i], s) == 0) return FALSE;
    }
    wcscpy(cfg->wifiList[cfg->wifiCount++], s);
    return TRUE;
}

static BOOL ConfigAddWifiLocked(const WCHAR *ssidRaw) {
    return ConfigAddWifiToCfg(&g_cfg, ssidRaw);
}

static BOOL ConfigAddAppToList(WCHAR list[][WG_MAX_NAME], int *count, const WCHAR *appRaw) {
    WCHAR s[WG_MAX_NAME];
    wcsncpy(s, appRaw, WG_MAX_NAME - 1);
    s[WG_MAX_NAME - 1] = L'\0';
    TrimInPlaceW(s);
    if (!s[0] || *count >= WG_MAX_RULES) return FALSE;
    const WCHAR *base = PathBaseNameW(s);
    if (_wcsicmp(base, g_selfExeName) == 0) return FALSE;
    for (int i = 0; i < *count; i++) {
        if (_wcsicmp(list[i], s) == 0) return FALSE;
    }
    wcscpy(list[(*count)++], s);
    return TRUE;
}

static BOOL ConfigAddAppLocked(const WCHAR *appRaw) {
    return ConfigAddAppToList(g_cfg.appList, &g_cfg.appCount, appRaw);
}

static BOOL ConfigAddBlockAppLocked(const WCHAR *appRaw) {
    return ConfigAddAppToList(g_cfg.blockAppList, &g_cfg.blockAppCount, appRaw);
}

static BOOL LoadConfigFromPath(const WCHAR *path, AppConfig *outCfg) {
    ZeroMemory(outCfg, sizeof(*outCfg));
    outCfg->enabled = TRUE;
    outCfg->minimizeToTray = TRUE;
    outCfg->mode = MODE_WIFI_OFF;
    outCfg->theme = THEME_SYSTEM;

    HANDLE hFile = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ, NULL,
                               OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (hFile == INVALID_HANDLE_VALUE) return FALSE;

    BOOL loaded = FALSE;
    DWORD sz = GetFileSize(hFile, NULL);
    if (sz > 0 && sz < 512 * 1024) {
        char *raw = (char *)malloc((size_t)sz + 1);
        if (raw) {
            DWORD rd = 0;
            if (ReadFile(hFile, raw, sz, &rd, NULL)) {
                loaded = TRUE;
                raw[rd] = '\0';
                char *start = raw;
                if (rd >= 3 && (unsigned char)raw[0] == 0xEF &&
                    (unsigned char)raw[1] == 0xBB && (unsigned char)raw[2] == 0xBF) {
                    start += 3;
                }
                int wLen = MultiByteToWideChar(CP_UTF8, 0, start, -1, NULL, 0);
                if (wLen > 0) {
                    WCHAR *wBuf = (WCHAR *)malloc((size_t)wLen * sizeof(WCHAR));
                    if (wBuf) {
                        MultiByteToWideChar(CP_UTF8, 0, start, -1, wBuf, wLen);
                        WCHAR *p = wBuf;
                        while (*p) {
                            WCHAR *nl = p;
                            while (*nl && *nl != L'\r' && *nl != L'\n') nl++;
                            WCHAR saved = *nl;
                            *nl = L'\0';
                            if (wcsncmp(p, L"enabled=", 8) == 0) {
                                outCfg->enabled = (p[8] != L'0');
                            } else if (wcsncmp(p, L"minimize_to_tray=", 17) == 0) {
                                outCfg->minimizeToTray = (p[17] != L'0');
                            } else if (wcsncmp(p, L"mode=", 5) == 0) {
                                int m = _wtoi(p + 5);
                                if (m >= MODE_WIFI_OFF && m <= MODE_BOTH) outCfg->mode = m;
                            } else if (wcsncmp(p, L"theme=", 6) == 0) {
                                int t = _wtoi(p + 6);
                                if (t >= THEME_SYSTEM && t <= THEME_DARK) outCfg->theme = t;
                            } else if (wcsncmp(p, L"wifi=", 5) == 0) {
                                const WCHAR *val = p + 5;
                                if (val[0] && outCfg->wifiCount < WG_MAX_RULES) {
                                    BOOL dup = FALSE;
                                    for (int i = 0; i < outCfg->wifiCount; i++) {
                                        if (_wcsicmp(outCfg->wifiList[i], val) == 0) { dup = TRUE; break; }
                                    }
                                    if (!dup) {
                                        wcsncpy(outCfg->wifiList[outCfg->wifiCount], val, WG_MAX_NAME - 1);
                                        outCfg->wifiList[outCfg->wifiCount][WG_MAX_NAME - 1] = L'\0';
                                        outCfg->wifiCount++;
                                    }
                                }
                            } else if (wcsncmp(p, L"app=", 4) == 0) {
                                ConfigAddAppToList(outCfg->appList, &outCfg->appCount, p + 4);
                            } else if (wcsncmp(p, L"block_app=", 10) == 0) {
                                ConfigAddAppToList(outCfg->blockAppList, &outCfg->blockAppCount, p + 10);
                            }
                            if (!saved) break;
                            p = nl + 1;
                            while (*p == L'\r' || *p == L'\n') p++;
                        }
                        free(wBuf);
                    }
                }
            }
            free(raw);
        }
    }
    CloseHandle(hFile);
    return loaded;
}

static BOOL SaveConfigToPath(const WCHAR *path, const AppConfig *cfg) {
    EnsureParentDirExists(path);
    size_t cap = (size_t)(cfg->wifiCount + cfg->appCount + cfg->blockAppCount + 8) * (WG_MAX_NAME + 20);
    if (cap < 1024) cap = 1024;
    WCHAR *wBuf = (WCHAR *)malloc(cap * sizeof(WCHAR));
    if (!wBuf) return FALSE;

    size_t pos = 0;
    pos += (size_t)_snwprintf(wBuf + pos, cap - pos,
                              L"enabled=%d\r\nminimize_to_tray=%d\r\nmode=%d\r\ntheme=%d\r\n",
                              cfg->enabled ? 1 : 0, cfg->minimizeToTray ? 1 : 0,
                              cfg->mode, cfg->theme);
    for (int i = 0; i < cfg->wifiCount; i++) {
        pos += (size_t)_snwprintf(wBuf + pos, cap - pos, L"wifi=%s\r\n", cfg->wifiList[i]);
    }
    for (int i = 0; i < cfg->appCount; i++) {
        pos += (size_t)_snwprintf(wBuf + pos, cap - pos, L"app=%s\r\n", cfg->appList[i]);
    }
    for (int i = 0; i < cfg->blockAppCount; i++) {
        pos += (size_t)_snwprintf(wBuf + pos, cap - pos, L"block_app=%s\r\n", cfg->blockAppList[i]);
    }

    BOOL ok = FALSE;
    int utf8Len = WideCharToMultiByte(CP_UTF8, 0, wBuf, -1, NULL, 0, NULL, NULL);
    if (utf8Len > 1) {
        char *utf8 = (char *)malloc((size_t)utf8Len);
        if (utf8) {
            WideCharToMultiByte(CP_UTF8, 0, wBuf, -1, utf8, utf8Len, NULL, NULL);
            HANDLE hFile = CreateFileW(path, GENERIC_WRITE, 0, NULL,
                                       CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
            if (hFile != INVALID_HANDLE_VALUE) {
                DWORD wr = 0;
                ok = WriteFile(hFile, utf8, (DWORD)(utf8Len - 1), &wr, NULL);
                CloseHandle(hFile);
            }
            free(utf8);
        }
    }
    free(wBuf);
    return ok;
}

static void LoadConfig(void) {
    ResolveDefaultConfigPath();
    AppConfig *tmp = (AppConfig *)calloc(1, sizeof(AppConfig));
    if (!tmp) return;
    LoadConfigFromPath(g_configPath, tmp);
    EnterCriticalSection(&g_cfgCs);
    g_cfg = *tmp;
    g_activeAppTab = (g_cfg.mode == MODE_BLOCK_APP) ? 1 : 0;
    LeaveCriticalSection(&g_cfgCs);
    free(tmp);
}

static void SaveConfig(void) {
    ResolveDefaultConfigPath();
    AppConfig *snap = (AppConfig *)malloc(sizeof(AppConfig));
    if (!snap) return;
    EnterCriticalSection(&g_cfgCs);
    *snap = g_cfg;
    LeaveCriticalSection(&g_cfgCs);
    SaveConfigToPath(g_configPath, snap);
    free(snap);
    if (g_hWakeEvent) SetEvent(g_hWakeEvent);
}

/* --------------------------------------------------------------------------
 * Auto-start registry helper (HKCU Run)
 * -------------------------------------------------------------------------- */
static BOOL IsAutoStartEnabled(void) {
    HKEY hKey = NULL;
    if (RegOpenKeyExW(HKEY_CURRENT_USER, kRunRegKey, 0, KEY_READ, &hKey) != ERROR_SUCCESS) {
        return FALSE;
    }
    WCHAR val[MAX_PATH * 2];
    DWORD sz = sizeof(val);
    DWORD type = 0;
    BOOL ok = (RegQueryValueExW(hKey, kRunRegName, NULL, &type, (LPBYTE)val, &sz) == ERROR_SUCCESS &&
               type == REG_SZ && val[0] != L'\0');
    RegCloseKey(hKey);
    return ok;
}

static void SetAutoStartEnabled(BOOL enable) {
    HKEY hKey = NULL;
    if (RegCreateKeyExW(HKEY_CURRENT_USER, kRunRegKey, 0, NULL, 0,
                        KEY_SET_VALUE, NULL, &hKey, NULL) != ERROR_SUCCESS) {
        return;
    }
    RegDeleteValueW(hKey, L"WifiGuard");
    if (enable) {
        WCHAR exePath[MAX_PATH] = {0};
        GetModuleFileNameW(NULL, exePath, MAX_PATH);
        WCHAR cmd[MAX_PATH + 32];
        _snwprintf(cmd, _countof(cmd), L"\"%s\" --minimized", exePath);
        cmd[_countof(cmd) - 1] = L'\0';
        RegSetValueExW(hKey, kRunRegName, 0, REG_SZ,
                       (const BYTE *)cmd, (DWORD)((wcslen(cmd) + 1) * sizeof(WCHAR)));
    } else {
        RegDeleteValueW(hKey, kRunRegName);
    }
    RegCloseKey(hKey);
}

/* --------------------------------------------------------------------------
 * System tray
 * -------------------------------------------------------------------------- */
static void TrayAddOrUpdate(HWND hWnd) {
    NOTIFYICONDATAW nid;
    ZeroMemory(&nid, sizeof(nid));
    nid.cbSize = sizeof(nid);
    nid.hWnd = hWnd;
    nid.uID = 1;
    nid.uFlags = NIF_MESSAGE | NIF_ICON | NIF_TIP;
    nid.uCallbackMessage = WM_APP_TRAY;
    nid.hIcon = g_hIconSmall ? g_hIconSmall : g_hIconBig;
    EnterCriticalSection(&g_cfgCs);
    BOOL en = g_cfg.enabled;
    LeaveCriticalSection(&g_cfgCs);
    wcsncpy(nid.szTip, en ? L"wififence - 守护运行中" : L"wififence - 已暂停",
            _countof(nid.szTip) - 1);
    if (!g_trayAdded) {
        g_trayAdded = Shell_NotifyIconW(NIM_ADD, &nid);
    } else {
        Shell_NotifyIconW(NIM_MODIFY, &nid);
    }
}

static void TrayRemove(HWND hWnd) {
    if (!g_trayAdded) return;
    NOTIFYICONDATAW nid;
    ZeroMemory(&nid, sizeof(nid));
    nid.cbSize = sizeof(nid);
    nid.hWnd = hWnd;
    nid.uID = 1;
    Shell_NotifyIconW(NIM_DELETE, &nid);
    g_trayAdded = FALSE;
}

static void ShowMainWindow(HWND hWnd) {
    ShowWindow(hWnd, IsIconic(hWnd) ? SW_RESTORE : SW_SHOW);
    SetForegroundWindow(hWnd);
}

static void ShowTrayMenu(HWND hWnd) {
    HMENU hMenu = CreatePopupMenu();
    if (!hMenu) return;
    EnterCriticalSection(&g_cfgCs);
    BOOL en = g_cfg.enabled;
    LeaveCriticalSection(&g_cfgCs);
    AppendMenuW(hMenu, MF_STRING, IDM_TRAY_OPEN, L"打开主界面");
    AppendMenuW(hMenu, MF_STRING, IDM_TRAY_TOGGLE, en ? L"暂停守护" : L"恢复守护");
    AppendMenuW(hMenu, MF_SEPARATOR, 0, NULL);
    AppendMenuW(hMenu, MF_STRING, IDM_TRAY_EXIT, L"退出程序");
    POINT pt;
    GetCursorPos(&pt);
    SetForegroundWindow(hWnd);
    TrackPopupMenu(hMenu, TPM_RIGHTBUTTON | TPM_BOTTOMALIGN, pt.x, pt.y, 0, hWnd, NULL);
    PostMessageW(hWnd, WM_NULL, 0, 0);
    DestroyMenu(hMenu);
}

/* --------------------------------------------------------------------------
 * Software icon helpers (SHGetFileInfoW + HIMAGELIST LVSIL_SMALL)
 * -------------------------------------------------------------------------- */
static HICON LoadDefaultExeIcon(void) {
    SHFILEINFOW sfi;
    ZeroMemory(&sfi, sizeof(sfi));
    if (SHGetFileInfoW(L"app.exe", FILE_ATTRIBUTE_NORMAL, &sfi, sizeof(sfi),
                       SHGFI_ICON | SHGFI_SMALLICON | SHGFI_USEFILEATTRIBUTES) && sfi.hIcon) {
        return sfi.hIcon;
    }
    return NULL;
}

static int AddExeIconToImageList(HIMAGELIST hIml, const WCHAR *exePath, int fallbackIdx) {
    if (!hIml || !exePath || !exePath[0]) return fallbackIdx;
    SHFILEINFOW sfi;
    ZeroMemory(&sfi, sizeof(sfi));
    if (SHGetFileInfoW(exePath, 0, &sfi, sizeof(sfi),
                       SHGFI_ICON | SHGFI_SMALLICON) && sfi.hIcon) {
        int idx = ImageList_AddIcon(hIml, sfi.hIcon);
        DestroyIcon(sfi.hIcon);
        if (idx >= 0) return idx;
    }
    return fallbackIdx;
}

static void EnsureMainAppImageList(void) {
    if (g_hAppImgList) return;
    int cx = GetSystemMetrics(SM_CXSMICON);
    int cy = GetSystemMetrics(SM_CYSMICON);
    if (cx < 16) cx = 16;
    if (cy < 16) cy = 16;
    g_hAppImgList = ImageList_Create(cx, cy, ILC_COLOR32 | ILC_MASK, 16, 32);
    if (g_hAppImgList) {
        HICON hDef = LoadDefaultExeIcon();
        if (hDef) {
            ImageList_AddIcon(g_hAppImgList, hDef);
            DestroyIcon(hDef);
        }
    }
}

static void RememberAppPath(const WCHAR *appName, const WCHAR *fullPath) {
    if (!appName || !appName[0] || !fullPath || !fullPath[0]) return;
    for (int i = 0; i < g_appIconCacheCount; i++) {
        if (_wcsicmp(g_appIconCache[i].name, appName) == 0) {
            if (_wcsicmp(g_appIconCache[i].path, fullPath) != 0) {
                wcsncpy(g_appIconCache[i].path, fullPath, MAX_PATH - 1);
                g_appIconCache[i].path[MAX_PATH - 1] = L'\0';
                g_appIconCache[i].imgIdx = -1;
            }
            return;
        }
    }
    if (g_appIconCacheCount >= WG_MAX_RULES) return;
    AppIconCacheEntry *e = &g_appIconCache[g_appIconCacheCount++];
    wcsncpy(e->name, appName, WG_MAX_NAME - 1);
    e->name[WG_MAX_NAME - 1] = L'\0';
    wcsncpy(e->path, fullPath, MAX_PATH - 1);
    e->path[MAX_PATH - 1] = L'\0';
    e->imgIdx = -1;
}

static int GetMainAppIconIndex(const WCHAR *appRule) {
    if (!g_hAppImgList || !appRule || !appRule[0]) return 0;
    int cacheIdx = -1;
    for (int i = 0; i < g_appIconCacheCount; i++) {
        if (_wcsicmp(g_appIconCache[i].name, appRule) == 0) {
            if (g_appIconCache[i].imgIdx >= 0) return g_appIconCache[i].imgIdx;
            cacheIdx = i;
            break;
        }
    }
    WCHAR pathBuf[MAX_PATH] = {0};
    if (cacheIdx >= 0 && g_appIconCache[cacheIdx].path[0]) {
        wcsncpy(pathBuf, g_appIconCache[cacheIdx].path, MAX_PATH - 1);
    } else {
        ProcessResolveExePath(appRule, pathBuf, MAX_PATH);
    }
    int imgIdx = AddExeIconToImageList(g_hAppImgList, pathBuf, 0);
    if (cacheIdx < 0 && g_appIconCacheCount < WG_MAX_RULES) {
        cacheIdx = g_appIconCacheCount++;
        wcsncpy(g_appIconCache[cacheIdx].name, appRule, WG_MAX_NAME - 1);
        g_appIconCache[cacheIdx].name[WG_MAX_NAME - 1] = L'\0';
    }
    if (cacheIdx >= 0) {
        if (pathBuf[0] && !g_appIconCache[cacheIdx].path[0]) {
            wcsncpy(g_appIconCache[cacheIdx].path, pathBuf, MAX_PATH - 1);
            g_appIconCache[cacheIdx].path[MAX_PATH - 1] = L'\0';
        }
        g_appIconCache[cacheIdx].imgIdx = imgIdx;
    }
    return imgIdx;
}

/* --------------------------------------------------------------------------
 * UI refresh helpers
 * -------------------------------------------------------------------------- */
static void RefreshRuleLists(void) {
    EnsureMainAppImageList();
    EnterCriticalSection(&g_cfgCs);
    SendMessageW(g_hListWifi, LB_RESETCONTENT, 0, 0);
    for (int i = 0; i < g_cfg.wifiCount; i++) {
        SendMessageW(g_hListWifi, LB_ADDSTRING, 0, (LPARAM)g_cfg.wifiList[i]);
    }
    int wifiOffCount = g_cfg.appCount;
    int blockCount = g_cfg.blockAppCount;
    int activeCount = (g_activeAppTab == 1) ? blockCount : wifiOffCount;
    WCHAR appSnap[WG_MAX_RULES][WG_MAX_NAME];
    for (int i = 0; i < activeCount; i++) {
        wcscpy(appSnap[i], (g_activeAppTab == 1) ? g_cfg.blockAppList[i] : g_cfg.appList[i]);
    }
    BOOL en = g_cfg.enabled;
    BOOL mtt = g_cfg.minimizeToTray;
    int mode = g_cfg.mode;
    int theme = g_cfg.theme;
    LeaveCriticalSection(&g_cfgCs);

    if (g_hBtnTabWifiOff && g_hBtnTabBlock) {
        WCHAR t1[64], t2[64];
        _snwprintf(t1, _countof(t1), L"%s启动程序时关闭WiFi (%d)", (g_activeAppTab == 0) ? L"● " : L"", wifiOffCount);
        _snwprintf(t2, _countof(t2), L"%s开启WiFi时禁止运行 (%d)", (g_activeAppTab == 1) ? L"● " : L"", blockCount);
        t1[_countof(t1) - 1] = L'\0';
        t2[_countof(t2) - 1] = L'\0';
        SetWindowTextW(g_hBtnTabWifiOff, t1);
        SetWindowTextW(g_hBtnTabBlock, t2);
    }
    if (g_hEditApp) {
        SendMessageW(g_hEditApp, EM_SETCUEBANNER, TRUE,
                     (LPARAM)((g_activeAppTab == 1) ? L"输入应用名（开启WiFi时禁止运行）..."
                                                    : L"输入应用名（启动程序时关闭WiFi）..."));
    }

    SendMessageW(g_hListApp, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(g_hListApp);
    for (int i = 0; i < activeCount; i++) {
        LVITEMW lvi;
        ZeroMemory(&lvi, sizeof(lvi));
        lvi.mask = LVIF_TEXT | LVIF_IMAGE;
        lvi.iItem = i;
        lvi.pszText = appSnap[i];
        lvi.iImage = GetMainAppIconIndex(appSnap[i]);
        ListView_InsertItem(g_hListApp, &lvi);
    }
    RECT rc;
    GetClientRect(g_hListApp, &rc);
    int colW = rc.right - rc.left - GetSystemMetrics(SM_CXVSCROLL) - S(4);
    if (colW < S(120)) colW = S(120);
    ListView_SetColumnWidth(g_hListApp, 0, colW);
    SendMessageW(g_hListApp, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(g_hListApp, NULL, TRUE);

    if (g_hComboMode) SendMessageW(g_hComboMode, CB_SETCURSEL, (WPARAM)mode, 0);
    if (g_hComboTheme) SendMessageW(g_hComboTheme, CB_SETCURSEL, (WPARAM)theme, 0);
    if (g_hLabelCfgPath) {
        WCHAR pLine[MAX_PATH + 32];
        _snwprintf(pLine, _countof(pLine), L"当前配置：%s", g_configPath);
        pLine[_countof(pLine) - 1] = L'\0';
        SetWindowTextW(g_hLabelCfgPath, pLine);
    }
    SetWindowTextW(g_hBtnToggle, en ? L"暂停守护" : L"恢复守护");
    SendMessageW(g_hChkCloseTray, BM_SETCHECK, mtt ? BST_CHECKED : BST_UNCHECKED, 0);
    if (!g_customConfig) {
        SendMessageW(g_hChkAutoStart, BM_SETCHECK,
                     IsAutoStartEnabled() ? BST_CHECKED : BST_UNCHECKED, 0);
    }
    TrayAddOrUpdate(g_hMainWnd);
}

static void ApplyStatusSnapshot(const StatusSnapshot *snap) {
    if (!snap || !g_hStatusLabel) return;
    WCHAR line[280];
    const WCHAR *stateStr = snap->enabled ? L"● 守护运行中" : L"○ 已暂停守护";
    if (snap->wifi.connected) {
        const WCHAR *tag = snap->matchedRule ? L" [受控 Wi-Fi]" : L"";
        _snwprintf(line, _countof(line), L"%s   |   当前 Wi-Fi：%s%s",
                   stateStr, snap->wifi.ssid[0] ? snap->wifi.ssid : snap->wifi.altName, tag);
    } else if (snap->wifi.radioOff) {
        _snwprintf(line, _countof(line), L"%s   |   当前状态：Wi-Fi 开关已关闭", stateStr);
    } else if (!snap->wifi.hasWifiAdapter) {
        _snwprintf(line, _countof(line), L"%s   |   当前状态：未检测到无线网卡 / 未连接 Wi-Fi", stateStr);
    } else {
        _snwprintf(line, _countof(line), L"%s   |   当前状态：未连接 Wi-Fi", stateStr);
    }
    line[_countof(line) - 1] = L'\0';
    SetWindowTextW(g_hStatusLabel, line);
    SetWindowTextW(g_hBtnToggle, snap->enabled ? L"暂停守护" : L"恢复守护");
}

/* --------------------------------------------------------------------------
 * TopMost Alert Popup Window (modeless, reused/updated if already open)
 * -------------------------------------------------------------------------- */
static void FillAlertControls(HWND hWnd, const AlertPayload *p) {
    WCHAR line[600];
    _snwprintf(line, _countof(line), L"触发网络：%s", p->ssid);
    line[_countof(line) - 1] = L'\0';
    SetDlgItemTextW(hWnd, IDC_ALERT_NET, line);

    _snwprintf(line, _countof(line), L"检测到后台应用：%s", p->matchedApps);
    line[_countof(line) - 1] = L'\0';
    SetDlgItemTextW(hWnd, IDC_ALERT_APP, line);

    _snwprintf(line, _countof(line), L"执行动作：%s", p->actionResult);
    line[_countof(line) - 1] = L'\0';
    SetDlgItemTextW(hWnd, IDC_ALERT_ACTION, line);

    _snwprintf(line, _countof(line), L"触发时间：%s", p->timestamp);
    line[_countof(line) - 1] = L'\0';
    SetDlgItemTextW(hWnd, IDC_ALERT_TIME, line);
}

static LRESULT CALLBACK AlertWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    switch (msg) {
        case WM_CREATE: {
            int pad = S(18);
            HWND hIcon = CreateWindowExW(0, L"STATIC", NULL,
                                         WS_CHILD | WS_VISIBLE | SS_ICON,
                                         pad + S(8), S(18), S(32), S(32), hWnd, NULL, g_hInst, NULL);
            SendMessageW(hIcon, STM_SETICON, (WPARAM)LoadIconW(NULL, IDI_WARNING), 0);

            HWND hTitle = CreateWindowExW(0, L"STATIC", L"已触发 Wi-Fi 安全守护",
                                          WS_CHILD | WS_VISIBLE,
                                          pad + S(50), S(20), S(360), S(28),
                                          hWnd, (HMENU)(UINT_PTR)IDC_ALERT_TITLE, g_hInst, NULL);
            SendMessageW(hTitle, WM_SETFONT, (WPARAM)g_hFontTitle, TRUE);

            int y = S(64);
            int ids[4] = {IDC_ALERT_NET, IDC_ALERT_APP, IDC_ALERT_ACTION, IDC_ALERT_TIME};
            int hs[4]  = {S(22), S(36), S(22), S(20)};
            for (int i = 0; i < 4; i++) {
                HWND hSt = CreateWindowExW(0, L"STATIC", L"",
                                           WS_CHILD | WS_VISIBLE | SS_LEFT,
                                           pad + S(8), y, S(412), hs[i],
                                           hWnd, (HMENU)(UINT_PTR)ids[i], g_hInst, NULL);
                SendMessageW(hSt, WM_SETFONT, (WPARAM)(i == 2 ? g_hFontBold : g_hFontBody), TRUE);
                y += hs[i] + S(6);
            }

            HWND hOpen = CreateWindowExW(0, L"BUTTON", L"打开设置",
                                         WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                         S(230), S(198), S(96), S(30),
                                         hWnd, (HMENU)(UINT_PTR)IDC_ALERT_OPEN, g_hInst, NULL);
            HWND hOk = CreateWindowExW(0, L"BUTTON", L"我知道了",
                                       WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                                       S(338), S(198), S(96), S(30),
                                       hWnd, (HMENU)(UINT_PTR)IDC_ALERT_OK, g_hInst, NULL);
            SendMessageW(hOpen, WM_SETFONT, (WPARAM)g_hFontBody, TRUE);
            SendMessageW(hOk, WM_SETFONT, (WPARAM)g_hFontBody, TRUE);
            ApplyThemeToWindow(hWnd);
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hWnd, &ps);
            RECT rc;
            GetClientRect(hWnd, &rc);
            FillRect(hdc, &rc, g_hBrushCard);
            RECT bar = {0, 0, S(6), rc.bottom};
            FillRect(hdc, &bar, g_hBrushAlertBar);
            EndPaint(hWnd, &ps);
            return 0;
        }
        case WM_CTLCOLORSTATIC: {
            HDC hdc = (HDC)wParam;
            HWND hCtl = (HWND)lParam;
            int id = GetDlgCtrlID(hCtl);
            SetBkMode(hdc, TRANSPARENT);
            if (id == IDC_ALERT_TITLE) SetTextColor(hdc, g_th.alertRed);
            else if (id == IDC_ALERT_ACTION) SetTextColor(hdc, g_th.actionTeal);
            else if (id == IDC_ALERT_TIME) SetTextColor(hdc, g_th.textMuted);
            else SetTextColor(hdc, g_th.textPrimary);
            return (LRESULT)g_hBrushCard;
        }
        case WM_CTLCOLORBTN: {
            HDC hdc = (HDC)wParam;
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, g_th.textPrimary);
            return (LRESULT)g_hBrushCard;
        }
        case WM_COMMAND: {
            int id = LOWORD(wParam);
            if (id == IDC_ALERT_OK || id == IDOK || id == IDCANCEL) {
                DestroyWindow(hWnd);
                return 0;
            }
            if (id == IDC_ALERT_OPEN) {
                DestroyWindow(hWnd);
                ShowMainWindow(g_hMainWnd);
                return 0;
            }
            break;
        }
        case WM_CLOSE:
            DestroyWindow(hWnd);
            return 0;
        case WM_DESTROY:
            g_hAlertWnd = NULL;
            return 0;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

static void ShowAlertPopup(const AlertPayload *p) {
    if (!g_hAlertWnd || !IsWindow(g_hAlertWnd)) {
        RECT wr = {0, 0, S(460), S(246)};
        AdjustWindowRectEx(&wr, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE,
                           WS_EX_TOPMOST | WS_EX_DLGMODALFRAME | WS_EX_APPWINDOW);
        int w = wr.right - wr.left;
        int h = wr.bottom - wr.top;
        RECT work;
        SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
        int x = work.left + (work.right - work.left - w) / 2;
        int y = work.top + (work.bottom - work.top - h) / 2;
        g_hAlertWnd = CreateWindowExW(
            WS_EX_TOPMOST | WS_EX_DLGMODALFRAME | WS_EX_APPWINDOW,
            kAlertClass, L"wififence - 安全提醒",
            WS_POPUP | WS_CAPTION | WS_SYSMENU,
            x, y, w, h, NULL, NULL, g_hInst, NULL);
        if (g_hAlertWnd) {
            SendMessageW(g_hAlertWnd, WM_SETICON, ICON_BIG, (LPARAM)g_hIconBig);
            SendMessageW(g_hAlertWnd, WM_SETICON, ICON_SMALL, (LPARAM)g_hIconSmall);
        }
    }
    if (g_hAlertWnd) {
        FillAlertControls(g_hAlertWnd, p);
        ShowWindow(g_hAlertWnd, SW_SHOW);
        SetWindowPos(g_hAlertWnd, HWND_TOPMOST, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE);
        SetForegroundWindow(g_hAlertWnd);
        MessageBeep(MB_ICONWARNING);
    }
}

/* --------------------------------------------------------------------------
 * Quick-Picker Modal Dialog (Wi-Fi networks / Running processes)
 * -------------------------------------------------------------------------- */
typedef struct PickerCtx {
    BOOL isAppPicker;
    BOOL done;
    BOOL accepted;
    BOOL scanning;
    BOOL populating;
    WifiScanList *scanList;   /* heap-allocated cache for Wi-Fi mode */
    ProcessList *appList;     /* heap-allocated cache for App mode */
    HIMAGELIST hAppImgList;   /* real small icons for App picker only */
    int *appIconIdx;          /* maps appList->items[i] -> hAppImgList index */
    NameList *checked;        /* persistent multi-select set owned by caller */
    HWND hHint;
    HWND hSearch;
    HWND hSearchClear;
    HWND hList;               /* WC_LISTVIEWW with LVS_EX_CHECKBOXES */
    HWND hSysChk;
    HWND hLocBtn;
    HWND hClearSelBtn;
    HWND hRescanBtn;
    HWND hAddBtn;
} PickerCtx;

static BOOL ContainsInsensitiveW(const WCHAR *haystack, const WCHAR *needle) {
    if (!needle || !needle[0]) return TRUE;
    if (!haystack || !haystack[0]) return FALSE;
    size_t nLen = wcslen(needle);
    for (const WCHAR *p = haystack; *p; p++) {
        if (_wcsnicmp(p, needle, nLen) == 0) return TRUE;
    }
    return FALSE;
}

static BOOL CheckedContains(const NameList *nl, const WCHAR *name) {
    if (!nl || !name || !name[0]) return FALSE;
    for (int i = 0; i < nl->count; i++) {
        if (_wcsicmp(nl->items[i], name) == 0) return TRUE;
    }
    return FALSE;
}

static void CheckedAdd(NameList *nl, const WCHAR *name) {
    if (!nl || !name || !name[0]) return;
    if (CheckedContains(nl, name)) return;
    if (nl->count >= WG_MAX_RULES) return;
    wcsncpy(nl->items[nl->count], name, WG_MAX_NAME - 1);
    nl->items[nl->count][WG_MAX_NAME - 1] = L'\0';
    nl->count++;
}

static void CheckedRemove(NameList *nl, const WCHAR *name) {
    if (!nl || !name || !name[0]) return;
    for (int i = 0; i < nl->count; i++) {
        if (_wcsicmp(nl->items[i], name) == 0) {
            for (int j = i; j < nl->count - 1; j++) {
                wcscpy(nl->items[j], nl->items[j + 1]);
            }
            nl->count--;
            return;
        }
    }
}

static const WCHAR *PickerGetRawName(const PickerCtx *ctx, LPARAM itemIdx) {
    if (!ctx || itemIdx < 0) return NULL;
    if (ctx->isAppPicker) {
        if (!ctx->appList || itemIdx >= ctx->appList->count) return NULL;
        return ctx->appList->items[itemIdx].name;
    }
    if (!ctx->scanList || itemIdx >= ctx->scanList->count) return NULL;
    return ctx->scanList->items[itemIdx].ssid;
}

static void PickerUpdateButtons(PickerCtx *ctx) {
    if (!ctx || !ctx->hAddBtn) return;
    int n = ctx->checked ? ctx->checked->count : 0;
    WCHAR txt[64];
    if (n > 0) {
        _snwprintf(txt, _countof(txt), L"添加选中 (%d)", n);
        txt[_countof(txt) - 1] = L'\0';
        SetWindowTextW(ctx->hAddBtn, txt);
    } else {
        SetWindowTextW(ctx->hAddBtn, L"添加选中");
    }
    if (ctx->hClearSelBtn) {
        EnableWindow(ctx->hClearSelBtn, n > 0);
        ShowWindow(ctx->hClearSelBtn, n > 0 ? SW_SHOW : SW_HIDE);
    }
}

static void PickerApplyFilter(PickerCtx *ctx) {
    if (!ctx || !ctx->hList) return;

    WCHAR query[128] = {0};
    if (ctx->hSearch) {
        GetWindowTextW(ctx->hSearch, query, _countof(query));
        TrimInPlaceW(query);
    }

    ctx->populating = TRUE;
    SendMessageW(ctx->hList, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(ctx->hList);

    int shown = 0;
    if (ctx->isAppPicker) {
        if (ctx->appList) {
            for (int i = 0; i < ctx->appList->count; i++) {
                const WCHAR *name = ctx->appList->items[i].name;
                if (!ContainsInsensitiveW(name, query)) continue;
                LVITEMW lvi;
                ZeroMemory(&lvi, sizeof(lvi));
                lvi.mask = LVIF_TEXT | LVIF_PARAM | LVIF_IMAGE;
                lvi.iItem = shown;
                lvi.pszText = (LPWSTR)name;
                lvi.lParam = (LPARAM)i;
                lvi.iImage = ctx->appIconIdx ? ctx->appIconIdx[i] : 0;
                int row = ListView_InsertItem(ctx->hList, &lvi);
                if (row >= 0) {
                    ListView_SetCheckState(ctx->hList, row, CheckedContains(ctx->checked, name));
                    shown++;
                }
            }
            WCHAR hint[220];
            if (ctx->appList->count == 0) {
                wcsncpy(hint, L"未获取到运行中的程序", _countof(hint) - 1);
            } else if (query[0]) {
                _snwprintf(hint, _countof(hint),
                           L"共 %d 个程序，匹配 “%s” 显示 %d 个（勾选可多选，双击可快速添加）：",
                           ctx->appList->count, query, shown);
            } else {
                _snwprintf(hint, _countof(hint),
                           L"共 %d 个运行中程序（勾选可多选，双击可快速添加）：",
                           ctx->appList->count);
            }
            hint[_countof(hint) - 1] = L'\0';
            SetWindowTextW(ctx->hHint, hint);
        }
    } else if (ctx->scanList) {
        for (int i = 0; i < ctx->scanList->count; i++) {
            const WifiScanItem *it = &ctx->scanList->items[i];
            if (!ContainsInsensitiveW(it->ssid, query)) continue;
            WCHAR rowText[220];
            if (it->isConnected) {
                _snwprintf(rowText, _countof(rowText), L"%s    [当前已连接 · 信号 %lu%%]",
                           it->ssid, (unsigned long)it->signalQuality);
            } else if (it->isInRange && it->isSaved) {
                _snwprintf(rowText, _countof(rowText), L"%s    [信号 %lu%% · 已保存]",
                           it->ssid, (unsigned long)it->signalQuality);
            } else if (it->isInRange && !it->isSecured) {
                _snwprintf(rowText, _countof(rowText), L"%s    [信号 %lu%% · 开放]",
                           it->ssid, (unsigned long)it->signalQuality);
            } else if (it->isInRange) {
                _snwprintf(rowText, _countof(rowText), L"%s    [信号 %lu%%]",
                           it->ssid, (unsigned long)it->signalQuality);
            } else {
                _snwprintf(rowText, _countof(rowText), L"%s    [不在附近 · 已保存]", it->ssid);
            }
            rowText[_countof(rowText) - 1] = L'\0';
            LVITEMW lvi;
            ZeroMemory(&lvi, sizeof(lvi));
            lvi.mask = LVIF_TEXT | LVIF_PARAM;
            lvi.iItem = shown;
            lvi.pszText = rowText;
            lvi.lParam = (LPARAM)i;
            int row = ListView_InsertItem(ctx->hList, &lvi);
            if (row >= 0) {
                ListView_SetCheckState(ctx->hList, row, CheckedContains(ctx->checked, it->ssid));
                shown++;
            }
        }

        if (ctx->hLocBtn) {
            ShowWindow(ctx->hLocBtn, ctx->scanList->locationDenied ? SW_SHOW : SW_HIDE);
        }

        WCHAR hint[220];
        if (ctx->scanList->locationDenied) {
            wcsncpy(hint, L"Windows 位置权限已关闭，系统阻止读取附近 Wi-Fi 扫描列表。请点击“开启定位权限”后重新扫描。",
                    _countof(hint) - 1);
        } else if (!ctx->scanList->wlanServiceActive || !ctx->scanList->hasWifiAdapter) {
            wcsncpy(hint, L"未检测到无线网卡或系统 WLAN 服务未运行（仍可在主界面直接输入 Wi-Fi 名）。",
                    _countof(hint) - 1);
        } else if (ctx->scanList->radioOff) {
            wcsncpy(hint, L"当前 Windows Wi-Fi 开关已关闭，请先开启系统 Wi-Fi 后点击“重新扫描”。",
                    _countof(hint) - 1);
        } else if (ctx->scanning) {
            _snwprintf(hint, _countof(hint),
                       L"正在调用 Windows 扫描附近 Wi-Fi...（已发现 %d 个，当前显示 %d 个，可勾选多选）",
                       ctx->scanList->inRangeCount, shown);
        } else if (ctx->scanList->count > 0 && query[0]) {
            _snwprintf(hint, _countof(hint),
                       L"已扫描到 %d 个附近 Wi-Fi，匹配 “%s” 显示 %d 个（勾选可多选）：",
                       ctx->scanList->inRangeCount, query, shown);
        } else if (ctx->scanList->count > 0) {
            _snwprintf(hint, _countof(hint),
                       L"已扫描到 %d 个附近 Wi-Fi，当前显示 %d 个（勾选可多选，双击可快速添加）：",
                       ctx->scanList->inRangeCount, shown);
        } else {
            wcsncpy(hint, L"暂未扫描到附近 Wi-Fi，可点击“重新扫描”或在主界面手动输入。",
                    _countof(hint) - 1);
        }
        hint[_countof(hint) - 1] = L'\0';
        SetWindowTextW(ctx->hHint, hint);
    }

    RECT rc;
    GetClientRect(ctx->hList, &rc);
    int colW = rc.right - rc.left - GetSystemMetrics(SM_CXVSCROLL) - S(4);
    if (colW < S(120)) colW = S(120);
    ListView_SetColumnWidth(ctx->hList, 0, colW);

    SendMessageW(ctx->hList, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(ctx->hList, NULL, TRUE);
    ctx->populating = FALSE;
    PickerUpdateButtons(ctx);
}

static void PickerReloadData(PickerCtx *ctx) {
    if (!ctx) return;
    if (ctx->isAppPicker) {
        if (ctx->appList) {
            BOOL incSys = (SendMessageW(ctx->hSysChk, BM_GETCHECK, 0, 0) == BST_CHECKED);
            ProcessListRunningWithPaths(incSys, ctx->appList);

            /* Rebuild small icon image list only on reload, never on search keystroke */
            int cx = GetSystemMetrics(SM_CXSMICON);
            int cy = GetSystemMetrics(SM_CYSMICON);
            if (cx < 16) cx = 16;
            if (cy < 16) cy = 16;
            HIMAGELIST oldIml = ctx->hAppImgList;
            ctx->hAppImgList = ImageList_Create(cx, cy, ILC_COLOR32 | ILC_MASK, 32, 32);
            if (ctx->hAppImgList) {
                HICON hDef = LoadDefaultExeIcon();
                if (hDef) {
                    ImageList_AddIcon(ctx->hAppImgList, hDef);
                    DestroyIcon(hDef);
                }
                for (int i = 0; i < ctx->appList->count; i++) {
                    int imgIdx = AddExeIconToImageList(
                        ctx->hAppImgList, ctx->appList->items[i].exePath, 0);
                    if (ctx->appIconIdx) ctx->appIconIdx[i] = imgIdx;
                }
            }
            ListView_SetImageList(ctx->hList, ctx->hAppImgList, LVSIL_SMALL);
            if (oldIml) ImageList_Destroy(oldIml);
        }
    } else {
        if (ctx->scanList) {
            BOOL incOffline = (SendMessageW(ctx->hSysChk, BM_GETCHECK, 0, 0) == BST_CHECKED);
            WifiGetScannedNetworks(incOffline, ctx->scanList);
        }
    }
    PickerApplyFilter(ctx);
}

static void PickerAcceptSelection(HWND hWnd, PickerCtx *ctx) {
    if (!ctx || !ctx->checked) return;
    if (ctx->checked->count == 0) {
        int pickIdx = ListView_GetNextItem(ctx->hList, -1, LVNI_SELECTED);
        if (pickIdx < 0 && ListView_GetItemCount(ctx->hList) == 1) {
            pickIdx = 0;
        }
        if (pickIdx >= 0) {
            LVITEMW lvi;
            ZeroMemory(&lvi, sizeof(lvi));
            lvi.mask = LVIF_PARAM;
            lvi.iItem = pickIdx;
            if (ListView_GetItem(ctx->hList, &lvi)) {
                const WCHAR *raw = PickerGetRawName(ctx, lvi.lParam);
                if (raw) CheckedAdd(ctx->checked, raw);
            }
        }
    }
    if (ctx->checked->count == 0) return;
    ctx->accepted = TRUE;
    ctx->done = TRUE;
    DestroyWindow(hWnd);
}

static LRESULT CALLBACK PickerWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    PickerCtx *ctx = (PickerCtx *)GetWindowLongPtrW(hWnd, GWLP_USERDATA);
    switch (msg) {
        case WM_CREATE: {
            CREATESTRUCTW *cs = (CREATESTRUCTW *)lParam;
            ctx = (PickerCtx *)cs->lpCreateParams;
            SetWindowLongPtrW(hWnd, GWLP_USERDATA, (LONG_PTR)ctx);

            ctx->hHint = CreateWindowExW(0, L"STATIC", L"", WS_CHILD | WS_VISIBLE,
                                         S(14), S(10), S(452), S(32),
                                         hWnd, (HMENU)(UINT_PTR)IDC_PICK_HINT, g_hInst, NULL);
            SendMessageW(ctx->hHint, WM_SETFONT, (WPARAM)g_hFontBody, TRUE);

            ctx->hSearch = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
                                           WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
                                           S(14), S(44), S(394), S(26),
                                           hWnd, (HMENU)(UINT_PTR)IDC_PICK_SEARCH, g_hInst, NULL);
            SendMessageW(ctx->hSearch, WM_SETFONT, (WPARAM)g_hFontBody, TRUE);
            SendMessageW(ctx->hSearch, EM_SETCUEBANNER, TRUE,
                         (LPARAM)(ctx->isAppPicker ? L"搜索应用进程名，如 steam、wechat..."
                                                   : L"搜索 Wi-Fi 名称 (SSID)..."));

            ctx->hSearchClear = CreateWindowExW(0, L"BUTTON", L"清除",
                                                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                                S(414), S(43), S(52), S(28),
                                                hWnd, (HMENU)(UINT_PTR)IDC_PICK_SEARCH_CLEAR, g_hInst, NULL);
            SendMessageW(ctx->hSearchClear, WM_SETFONT, (WPARAM)g_hFontBody, TRUE);

            ctx->hList = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, NULL,
                                         WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL |
                                         LVS_REPORT | LVS_NOCOLUMNHEADER | LVS_SHOWSELALWAYS,
                                         S(14), S(78), S(452), S(254),
                                         hWnd, (HMENU)(UINT_PTR)IDC_PICK_LIST, g_hInst, NULL);
            SendMessageW(ctx->hList, WM_SETFONT, (WPARAM)g_hFontBody, TRUE);
            ListView_SetExtendedListViewStyle(ctx->hList,
                LVS_EX_CHECKBOXES | LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);

            LVCOLUMNW col;
            ZeroMemory(&col, sizeof(col));
            col.mask = LVCF_WIDTH;
            col.cx = S(426);
            ListView_InsertColumn(ctx->hList, 0, &col);

            ctx->hSysChk = CreateWindowExW(
                0, L"BUTTON",
                ctx->isAppPicker ? L"显示系统进程" : L"显示不在附近的已存 Wi-Fi",
                WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_AUTOCHECKBOX,
                S(14), S(340), S(ctx->isAppPicker ? 140 : 210), S(24),
                hWnd, (HMENU)(UINT_PTR)IDC_PICK_SYSCHK, g_hInst, NULL);
            SendMessageW(ctx->hSysChk, WM_SETFONT, (WPARAM)g_hFontBody, TRUE);

            ctx->hClearSelBtn = CreateWindowExW(0, L"BUTTON", L"清空已选",
                                                WS_CHILD | WS_TABSTOP | BS_PUSHBUTTON,
                                                S(246), S(338), S(86), S(26),
                                                hWnd, (HMENU)(UINT_PTR)IDC_PICK_CLEAR_SEL, g_hInst, NULL);
            SendMessageW(ctx->hClearSelBtn, WM_SETFONT, (WPARAM)g_hFontBody, TRUE);

            if (!ctx->isAppPicker) {
                ctx->hLocBtn = CreateWindowExW(0, L"BUTTON", L"开启定位权限...",
                                               WS_CHILD | WS_TABSTOP | BS_PUSHBUTTON,
                                               S(342), S(338), S(124), S(26),
                                               hWnd, (HMENU)(UINT_PTR)IDC_PICK_LOC_BTN, g_hInst, NULL);
                SendMessageW(ctx->hLocBtn, WM_SETFONT, (WPARAM)g_hFontBody, TRUE);
            }

            ctx->hRescanBtn = CreateWindowExW(0, L"BUTTON",
                                              ctx->isAppPicker ? L"刷新列表" : L"重新扫描",
                                              WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                              S(14), S(378), S(96), S(28),
                                              hWnd, (HMENU)(UINT_PTR)IDC_PICK_RESCAN, g_hInst, NULL);
            SendMessageW(ctx->hRescanBtn, WM_SETFONT, (WPARAM)g_hFontBody, TRUE);

            ctx->hAddBtn = CreateWindowExW(0, L"BUTTON", L"添加选中",
                                           WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_DEFPUSHBUTTON,
                                           S(250), S(378), S(118), S(28),
                                           hWnd, (HMENU)(UINT_PTR)IDC_PICK_ADD, g_hInst, NULL);
            HWND hCan = CreateWindowExW(0, L"BUTTON", L"取消",
                                        WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_PUSHBUTTON,
                                        S(374), S(378), S(92), S(28),
                                        hWnd, (HMENU)(UINT_PTR)IDC_PICK_CANCEL, g_hInst, NULL);
            SendMessageW(ctx->hAddBtn, WM_SETFONT, (WPARAM)g_hFontBody, TRUE);
            SendMessageW(hCan, WM_SETFONT, (WPARAM)g_hFontBody, TRUE);

            if (ctx->isAppPicker) {
                ctx->appList = (ProcessList *)calloc(1, sizeof(ProcessList));
                ctx->appIconIdx = (int *)calloc(WG_MAX_RULES, sizeof(int));
            } else {
                ctx->scanList = (WifiScanList *)calloc(1, sizeof(WifiScanList));
                WifiSetScanNotifyWindow(hWnd, WM_APP_SCAN_DONE);
                if (WifiTriggerScan()) {
                    ctx->scanning = TRUE;
                    SetTimer(hWnd, IDT_PICK_SCAN_POLL, 2500, NULL);
                }
            }
            PickerReloadData(ctx);
            ApplyThemeToWindow(hWnd);
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hWnd, &ps);
            RECT rc;
            GetClientRect(hWnd, &rc);
            FillRect(hdc, &rc, g_hBrushBg);
            EndPaint(hWnd, &ps);
            return 0;
        }
        case WM_CTLCOLORSTATIC:
        case WM_CTLCOLORBTN: {
            HDC hdc = (HDC)wParam;
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, g_th.textSecondary);
            return (LRESULT)g_hBrushBg;
        }
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX: {
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, g_th.textPrimary);
            SetBkColor(hdc, g_th.inputBg);
            return (LRESULT)g_hBrushInput;
        }
        case WM_NOTIFY: {
            NMHDR *hdr = (NMHDR *)lParam;
            if (ctx && hdr && hdr->idFrom == IDC_PICK_LIST) {
                if (hdr->code == LVN_ITEMCHANGED) {
                    if (ctx->populating) return 0;
                    NMLISTVIEW *pnm = (NMLISTVIEW *)lParam;
                    if (((pnm->uOldState ^ pnm->uNewState) & LVIS_STATEIMAGEMASK) != 0) {
                        LVITEMW lvi;
                        ZeroMemory(&lvi, sizeof(lvi));
                        lvi.mask = LVIF_PARAM;
                        lvi.iItem = pnm->iItem;
                        if (ListView_GetItem(ctx->hList, &lvi)) {
                            const WCHAR *raw = PickerGetRawName(ctx, lvi.lParam);
                            if (raw) {
                                BOOL nowChecked = (((pnm->uNewState & LVIS_STATEIMAGEMASK) >> 12) == 2);
                                if (nowChecked) CheckedAdd(ctx->checked, raw);
                                else CheckedRemove(ctx->checked, raw);
                                PickerUpdateButtons(ctx);
                            }
                        }
                    }
                    return 0;
                }
                if (hdr->code == NM_CLICK) {
                    NMITEMACTIVATE *pia = (NMITEMACTIVATE *)lParam;
                    LVHITTESTINFO hti;
                    ZeroMemory(&hti, sizeof(hti));
                    hti.pt = pia->ptAction;
                    ListView_HitTest(ctx->hList, &hti);
                    if (hti.iItem >= 0 &&
                        (hti.flags & LVHT_ONITEMSTATEICON) == 0 &&
                        (hti.flags & (LVHT_ONITEMLABEL | LVHT_ONITEMICON)) != 0) {
                        BOOL cur = ListView_GetCheckState(ctx->hList, hti.iItem);
                        ListView_SetCheckState(ctx->hList, hti.iItem, !cur);
                    }
                    return 0;
                }
                if (hdr->code == NM_DBLCLK) {
                    NMITEMACTIVATE *pia = (NMITEMACTIVATE *)lParam;
                    if (pia->iItem >= 0) {
                        LVITEMW lvi;
                        ZeroMemory(&lvi, sizeof(lvi));
                        lvi.mask = LVIF_PARAM;
                        lvi.iItem = pia->iItem;
                        if (ListView_GetItem(ctx->hList, &lvi)) {
                            const WCHAR *raw = PickerGetRawName(ctx, lvi.lParam);
                            if (raw) CheckedAdd(ctx->checked, raw);
                        }
                        PickerAcceptSelection(hWnd, ctx);
                    }
                    return 0;
                }
            }
            break;
        }
        case WM_APP_SCAN_DONE:
        case WM_TIMER:
            if (msg == WM_APP_SCAN_DONE || wParam == IDT_PICK_SCAN_POLL) {
                KillTimer(hWnd, IDT_PICK_SCAN_POLL);
                if (ctx) {
                    ctx->scanning = FALSE;
                    PickerReloadData(ctx);
                }
                return 0;
            }
            break;
        case WM_COMMAND: {
            int id = LOWORD(wParam);
            int code = HIWORD(wParam);
            if (id == IDC_PICK_SEARCH && code == EN_CHANGE) {
                PickerApplyFilter(ctx);
                return 0;
            }
            if (id == IDC_PICK_SEARCH_CLEAR && ctx && ctx->hSearch) {
                SetWindowTextW(ctx->hSearch, L"");
                SetFocus(ctx->hSearch);
                return 0;
            }
            if (id == IDC_PICK_CLEAR_SEL && ctx && ctx->checked) {
                ctx->checked->count = 0;
                PickerApplyFilter(ctx);
                return 0;
            }
            if (id == IDC_PICK_SYSCHK) {
                PickerReloadData(ctx);
                return 0;
            }
            if (id == IDC_PICK_RESCAN && ctx) {
                if (!ctx->isAppPicker) {
                    ctx->scanning = WifiTriggerScan();
                    if (ctx->scanning) {
                        SetTimer(hWnd, IDT_PICK_SCAN_POLL, 2500, NULL);
                    }
                }
                PickerReloadData(ctx);
                return 0;
            }
            if (id == IDC_PICK_LOC_BTN) {
                ShellExecuteW(hWnd, L"open", L"ms-settings:privacy-location",
                              NULL, NULL, SW_SHOWNORMAL);
                return 0;
            }
            if (id == IDC_PICK_ADD || id == IDOK) {
                PickerAcceptSelection(hWnd, ctx);
                return 0;
            }
            if (id == IDC_PICK_CANCEL || id == IDCANCEL) {
                if (ctx) ctx->done = TRUE;
                DestroyWindow(hWnd);
                return 0;
            }
            break;
        }
        case WM_CLOSE:
            if (ctx) ctx->done = TRUE;
            DestroyWindow(hWnd);
            return 0;
        case WM_DESTROY:
            if (ctx) {
                if (!ctx->isAppPicker) {
                    KillTimer(hWnd, IDT_PICK_SCAN_POLL);
                    WifiSetScanNotifyWindow(NULL, 0);
                    free(ctx->scanList);
                    ctx->scanList = NULL;
                } else {
                    if (ctx->accepted && ctx->appList && ctx->checked) {
                        for (int i = 0; i < ctx->checked->count; i++) {
                            for (int j = 0; j < ctx->appList->count; j++) {
                                if (_wcsicmp(ctx->checked->items[i], ctx->appList->items[j].name) == 0) {
                                    RememberAppPath(ctx->appList->items[j].name, ctx->appList->items[j].exePath);
                                    break;
                                }
                            }
                        }
                    }
                    if (ctx->hList) ListView_SetImageList(ctx->hList, NULL, LVSIL_SMALL);
                    if (ctx->hAppImgList) {
                        ImageList_Destroy(ctx->hAppImgList);
                        ctx->hAppImgList = NULL;
                    }
                    free(ctx->appIconIdx);
                    ctx->appIconIdx = NULL;
                    free(ctx->appList);
                    ctx->appList = NULL;
                }
            }
            return 0;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

static int RunPickerDialog(HWND hOwner, BOOL isAppPicker, NameList *outSelected) {
    ZeroMemory(outSelected, sizeof(*outSelected));
    PickerCtx ctx;
    ZeroMemory(&ctx, sizeof(ctx));
    ctx.isAppPicker = isAppPicker;
    ctx.checked = outSelected;

    RECT wr = {0, 0, S(480), S(424)};
    AdjustWindowRectEx(&wr, WS_POPUP | WS_CAPTION | WS_SYSMENU, FALSE, WS_EX_DLGMODALFRAME);
    int w = wr.right - wr.left;
    int h = wr.bottom - wr.top;
    RECT rcOwner;
    GetWindowRect(hOwner, &rcOwner);
    int x = rcOwner.left + (rcOwner.right - rcOwner.left - w) / 2;
    int y = rcOwner.top + (rcOwner.bottom - rcOwner.top - h) / 2;

    EnableWindow(hOwner, FALSE);
    HWND hDlg = CreateWindowExW(
        WS_EX_DLGMODALFRAME, kPickerClass,
        isAppPicker ? L"选择运行中的程序（支持搜索与多选）" : L"扫描选择 Wi-Fi（支持搜索与多选）",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
        x, y, w, h, hOwner, NULL, g_hInst, &ctx);
    if (!hDlg) {
        EnableWindow(hOwner, TRUE);
        return 0;
    }

    MSG msg;
    while (!ctx.done && GetMessageW(&msg, NULL, 0, 0)) {
        if (!IsDialogMessageW(hDlg, &msg)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
        }
    }
    EnableWindow(hOwner, TRUE);
    SetForegroundWindow(hOwner);
    return ctx.accepted ? outSelected->count : 0;
}

/* --------------------------------------------------------------------------
 * Subclass for Edit boxes (Enter key adds rule cleanly)
 * -------------------------------------------------------------------------- */
static LRESULT CALLBACK EditEnterProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    BOOL isWifi = (hWnd == g_hEditWifi);
    WNDPROC orig = isWifi ? g_origEditProcWifi : g_origEditProcApp;
    if (msg == WM_KEYDOWN && wParam == VK_RETURN) {
        PostMessageW(GetParent(hWnd), WM_COMMAND,
                     MAKEWPARAM(isWifi ? IDC_BTN_WIFI_ADD : IDC_BTN_APP_ADD, BN_CLICKED),
                     (LPARAM)hWnd);
        return 0;
    }
    if (msg == WM_CHAR && wParam == L'\r') return 0;
    return CallWindowProcW(orig, hWnd, msg, wParam, lParam);
}

/* --------------------------------------------------------------------------
 * Background Monitor Worker Thread (MTA for WinRT Radio API + COM NLM)
 * -------------------------------------------------------------------------- */
static unsigned __stdcall MonitorWorkerProc(void *arg) {
    (void)arg;
    CoInitializeEx(NULL, COINIT_MULTITHREADED);
    WifiStartEventWatch(g_hWakeEvent);

    ULONGLONG lastWifiTriggerTick = 0;
    ULONGLONG lastBlockAlertTick = 0;
    BOOL hasLastSnap = FALSE;
    StatusSnapshot lastSnap;
    ZeroMemory(&lastSnap, sizeof(lastSnap));

    while (InterlockedCompareExchange(&g_stopFlag, 0, 0) == 0) {
        AppConfig *snapPtr = (AppConfig *)malloc(sizeof(AppConfig));
        if (!snapPtr) { Sleep(500); continue; }
        EnterCriticalSection(&g_cfgCs);
        *snapPtr = g_cfg;
        LeaveCriticalSection(&g_cfgCs);

        WifiStatus wst;
        WifiQueryCurrent(&wst);

        BOOL matchedWifi = FALSE;
        WCHAR matchedSsid[128] = {0};
        if (wst.connected) {
            for (int i = 0; i < snapPtr->wifiCount; i++) {
                if (WifiMatchesRule(&wst, snapPtr->wifiList[i])) {
                    matchedWifi = TRUE;
                    wcsncpy(matchedSsid, snapPtr->wifiList[i], _countof(matchedSsid) - 1);
                    break;
                }
            }
        }

        /* Push status update to UI only when state actually changes */
        if (!hasLastSnap ||
            lastSnap.enabled != snapPtr->enabled ||
            lastSnap.matchedRule != matchedWifi ||
            lastSnap.wifi.hasWifiAdapter != wst.hasWifiAdapter ||
            lastSnap.wifi.radioOff != wst.radioOff ||
            lastSnap.wifi.connected != wst.connected ||
            _wcsicmp(lastSnap.wifi.ssid, wst.ssid) != 0) {
            lastSnap.enabled = snapPtr->enabled;
            lastSnap.wifi = wst;
            lastSnap.matchedRule = matchedWifi;
            hasLastSnap = TRUE;

            StatusSnapshot *heapSnap = (StatusSnapshot *)malloc(sizeof(StatusSnapshot));
            if (heapSnap && g_hMainWnd) {
                *heapSnap = lastSnap;
                if (!PostMessageW(g_hMainWnd, WM_APP_STATUS_UPDATE, 0, (LPARAM)heapSnap)) {
                    free(heapSnap);
                }
            } else {
                free(heapSnap);
            }
        }

        DWORD waitMs = 1000;
        BOOL checkWifiOff = (snapPtr->mode == MODE_WIFI_OFF || snapPtr->mode == MODE_BOTH) &&
                            snapPtr->appCount > 0;
        BOOL checkBlock   = (snapPtr->mode == MODE_BLOCK_APP || snapPtr->mode == MODE_BOTH) &&
                            snapPtr->blockAppCount > 0;

        if (snapPtr->enabled && matchedWifi && (checkWifiOff || checkBlock)) {
            waitMs = 400;
            ULONGLONG now = GetTickCount64();

            /* Priority 1: Immediately terminate blocked apps */
            if (checkBlock) {
                WCHAR blockedSummary[512] = {0};
                int killed = 0, failed = 0;
                ProcessTerminateConfigured(snapPtr->blockAppList, snapPtr->blockAppCount,
                                           blockedSummary, _countof(blockedSummary),
                                           &killed, &failed);
                if (killed > 0 || failed > 0) {
                    ULONGLONG throttle = (killed > 0) ? 2000 : 10000;
                    if (lastBlockAlertTick == 0 || (now - lastBlockAlertTick) >= throttle) {
                        lastBlockAlertTick = now;
                        SYSTEMTIME lt;
                        GetLocalTime(&lt);
                        AlertPayload *ap = (AlertPayload *)calloc(1, sizeof(AlertPayload));
                        if (ap && g_hMainWnd) {
                            wcsncpy(ap->ssid, matchedSsid[0] ? matchedSsid : wst.ssid,
                                    _countof(ap->ssid) - 1);
                            wcsncpy(ap->matchedApps, blockedSummary, _countof(ap->matchedApps) - 1);
                            if (killed > 0 && failed == 0) {
                                wcsncpy(ap->actionResult, L"已立即禁止并结束指定程序运行",
                                        _countof(ap->actionResult) - 1);
                            } else if (killed > 0 && failed > 0) {
                                wcsncpy(ap->actionResult, L"已结束部分进程（个别高权限进程需管理员权限）",
                                        _countof(ap->actionResult) - 1);
                            } else {
                                wcsncpy(ap->actionResult, L"拦截失败：目标程序权限较高，请以管理员身份运行",
                                        _countof(ap->actionResult) - 1);
                            }
                            _snwprintf(ap->timestamp, _countof(ap->timestamp),
                                       L"%04u-%02u-%02u %02u:%02u:%02u",
                                       lt.wYear, lt.wMonth, lt.wDay,
                                       lt.wHour, lt.wMinute, lt.wSecond);
                            if (!PostMessageW(g_hMainWnd, WM_APP_TRIGGER_ALERT, 0, (LPARAM)ap)) {
                                free(ap);
                            }
                        } else {
                            free(ap);
                        }
                    }
                }
            }

            /* Priority 2: Turn off Windows Wi-Fi switch when restricted app runs */
            if (checkWifiOff) {
                if (lastWifiTriggerTick == 0 || (now - lastWifiTriggerTick) >= 3000) {
                    WCHAR matchedApps[512] = {0};
                    int found = ProcessScanConfigured(snapPtr->appList, snapPtr->appCount,
                                                      matchedApps, _countof(matchedApps));
                    if (found > 0) {
                        lastWifiTriggerTick = now;
                        WCHAR actionRes[160] = {0};
                        WifiTurnOffSwitch(actionRes, _countof(actionRes));

                        SYSTEMTIME lt;
                        GetLocalTime(&lt);
                        AlertPayload *ap = (AlertPayload *)calloc(1, sizeof(AlertPayload));
                        if (ap && g_hMainWnd) {
                            wcsncpy(ap->ssid, matchedSsid[0] ? matchedSsid : wst.ssid,
                                    _countof(ap->ssid) - 1);
                            wcsncpy(ap->matchedApps, matchedApps, _countof(ap->matchedApps) - 1);
                            wcsncpy(ap->actionResult, actionRes, _countof(ap->actionResult) - 1);
                            _snwprintf(ap->timestamp, _countof(ap->timestamp),
                                       L"%04u-%02u-%02u %02u:%02u:%02u",
                                       lt.wYear, lt.wMonth, lt.wDay,
                                       lt.wHour, lt.wMinute, lt.wSecond);
                            if (!PostMessageW(g_hMainWnd, WM_APP_TRIGGER_ALERT, 0, (LPARAM)ap)) {
                                free(ap);
                            }
                        } else {
                            free(ap);
                        }
                        hasLastSnap = FALSE;
                    }
                }
            }
        }
        free(snapPtr);

        HANDLE handles[2] = {g_hStopEvent, g_hWakeEvent};
        DWORD wr = WaitForMultipleObjects(2, handles, FALSE, waitMs);
        if (wr == WAIT_OBJECT_0) break;
    }

    WifiStopEventWatch();
    CoUninitialize();
    return 0;
}

/* --------------------------------------------------------------------------
 * Main Window Actions
 * -------------------------------------------------------------------------- */
static void AddWifiFromEdit(HWND hWnd) {
    WCHAR txt[WG_MAX_NAME] = {0};
    GetWindowTextW(g_hEditWifi, txt, WG_MAX_NAME);
    TrimInPlaceW(txt);
    if (!txt[0]) return;
    EnterCriticalSection(&g_cfgCs);
    BOOL added = ConfigAddWifiLocked(txt);
    LeaveCriticalSection(&g_cfgCs);
    if (added) {
        SetWindowTextW(g_hEditWifi, L"");
        SaveConfig();
        RefreshRuleLists();
    } else {
        MessageBoxW(hWnd, L"该 Wi-Fi 名称已存在或数量已达上限。", L"提示", MB_OK | MB_ICONINFORMATION);
    }
}

static void AddAppFromEdit(HWND hWnd) {
    WCHAR txt[WG_MAX_NAME] = {0};
    GetWindowTextW(g_hEditApp, txt, WG_MAX_NAME);
    TrimInPlaceW(txt);
    if (!txt[0]) return;
    if (_wcsicmp(PathBaseNameW(txt), g_selfExeName) == 0) {
        MessageBoxW(hWnd, L"不能添加 wififence 自身程序。", L"提示", MB_OK | MB_ICONWARNING);
        return;
    }
    EnterCriticalSection(&g_cfgCs);
    BOOL added = (g_activeAppTab == 1) ? ConfigAddBlockAppLocked(txt) : ConfigAddAppLocked(txt);
    LeaveCriticalSection(&g_cfgCs);
    if (added) {
        SetWindowTextW(g_hEditApp, L"");
        SaveConfig();
        RefreshRuleLists();
    } else {
        MessageBoxW(hWnd, L"该应用已在当前名单中或数量已达上限。", L"提示", MB_OK | MB_ICONINFORMATION);
    }
}

static void DeleteSelectedWifi(void) {
    int count = (int)SendMessageW(g_hListWifi, LB_GETSELCOUNT, 0, 0);
    if (count <= 0) return;
    int *sels = (int *)malloc((size_t)count * sizeof(int));
    if (!sels) return;
    int got = (int)SendMessageW(g_hListWifi, LB_GETSELITEMS, (WPARAM)count, (LPARAM)sels);
    if (got > 0) {
        EnterCriticalSection(&g_cfgCs);
        for (int k = got - 1; k >= 0; k--) {
            int sel = sels[k];
            if (sel >= 0 && sel < g_cfg.wifiCount) {
                for (int i = sel; i < g_cfg.wifiCount - 1; i++) {
                    wcscpy(g_cfg.wifiList[i], g_cfg.wifiList[i + 1]);
                }
                g_cfg.wifiCount--;
            }
        }
        LeaveCriticalSection(&g_cfgCs);
        SaveConfig();
        RefreshRuleLists();
    }
    free(sels);
}

static void DeleteSelectedApp(void) {
    int count = (int)ListView_GetSelectedCount(g_hListApp);
    if (count <= 0) return;
    int *sels = (int *)malloc((size_t)count * sizeof(int));
    if (!sels) return;
    int got = 0;
    int idx = -1;
    while ((idx = ListView_GetNextItem(g_hListApp, idx, LVNI_SELECTED)) >= 0 && got < count) {
        sels[got++] = idx;
    }
    if (got > 0) {
        EnterCriticalSection(&g_cfgCs);
        WCHAR (*list)[WG_MAX_NAME] = (g_activeAppTab == 1) ? g_cfg.blockAppList : g_cfg.appList;
        int *pCount = (g_activeAppTab == 1) ? &g_cfg.blockAppCount : &g_cfg.appCount;
        for (int k = got - 1; k >= 0; k--) {
            int sel = sels[k];
            if (sel >= 0 && sel < *pCount) {
                for (int i = sel; i < *pCount - 1; i++) {
                    wcscpy(list[i], list[i + 1]);
                }
                (*pCount)--;
            }
        }
        LeaveCriticalSection(&g_cfgCs);
        SaveConfig();
        RefreshRuleLists();
    }
    free(sels);
}

static void ExportConfigDialog(HWND hWnd) {
    WCHAR fileBuf[MAX_PATH] = L"wififence_backup.cfg";
    OPENFILENAMEW ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hWnd;
    ofn.lpstrFilter = L"配置文件 (*.cfg)\0*.cfg\0所有文件 (*.*)\0*.*\0";
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"cfg";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetSaveFileNameW(&ofn)) {
        AppConfig *snap = (AppConfig *)malloc(sizeof(AppConfig));
        if (!snap) return;
        EnterCriticalSection(&g_cfgCs);
        *snap = g_cfg;
        LeaveCriticalSection(&g_cfgCs);
        BOOL ok = SaveConfigToPath(fileBuf, snap);
        free(snap);
        MessageBoxW(hWnd, ok ? L"配置文件已成功导出！" : L"导出配置文件失败，请检查目录权限。",
                    L"导出配置", MB_OK | (ok ? MB_ICONINFORMATION : MB_ICONERROR));
    }
}

static void ImportConfigDialog(HWND hWnd) {
    WCHAR fileBuf[MAX_PATH] = {0};
    OPENFILENAMEW ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hWnd;
    ofn.lpstrFilter = L"配置文件 (*.cfg)\0*.cfg\0所有文件 (*.*)\0*.*\0";
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = MAX_PATH;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetOpenFileNameW(&ofn)) {
        AppConfig *imp = (AppConfig *)calloc(1, sizeof(AppConfig));
        if (!imp) return;
        if (LoadConfigFromPath(fileBuf, imp)) {
            EnterCriticalSection(&g_cfgCs);
            g_cfg = *imp;
            g_activeAppTab = (g_cfg.mode == MODE_BLOCK_APP) ? 1 : 0;
            LeaveCriticalSection(&g_cfgCs);
            SaveConfig();
            ApplyAppTheme();
            RefreshRuleLists();
            WCHAR msg[200];
            _snwprintf(msg, _countof(msg),
                       L"导入成功！\r\nWi-Fi：%d 个\r\n关 Wi-Fi 应用：%d 个\r\n禁运行应用：%d 个",
                       imp->wifiCount, imp->appCount, imp->blockAppCount);
            msg[_countof(msg) - 1] = L'\0';
            MessageBoxW(hWnd, msg, L"导入配置", MB_OK | MB_ICONINFORMATION);
        } else {
            MessageBoxW(hWnd, L"无法读取所选配置文件。", L"导入配置", MB_OK | MB_ICONERROR);
        }
        free(imp);
    }
}

static void ChangeConfigPathDialog(HWND hWnd) {
    WCHAR fileBuf[MAX_PATH] = {0};
    wcsncpy(fileBuf, g_configPath, MAX_PATH - 1);
    OPENFILENAMEW ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hWnd;
    ofn.lpstrFilter = L"配置文件 (*.cfg)\0*.cfg\0所有文件 (*.*)\0*.*\0";
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = MAX_PATH;
    ofn.lpstrDefExt = L"cfg";
    ofn.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
    if (GetSaveFileNameW(&ofn)) {
        wcsncpy(g_configPath, fileBuf, MAX_PATH - 1);
        g_configPath[MAX_PATH - 1] = L'\0';
        if (!g_customConfig) {
            WriteRegCustomConfigPath(g_configPath);
        }
        SaveConfig();
        RefreshRuleLists();
        WCHAR msg[MAX_PATH + 64];
        _snwprintf(msg, _countof(msg), L"配置保存位置已更新为：\r\n%s", g_configPath);
        msg[_countof(msg) - 1] = L'\0';
        MessageBoxW(hWnd, msg, L"保存位置", MB_OK | MB_ICONINFORMATION);
    }
}

static void BrowseAppExe(HWND hWnd) {
    const DWORD kBufChars = 4096;
    WCHAR *fileBuf = (WCHAR *)calloc(kBufChars, sizeof(WCHAR));
    if (!fileBuf) return;

    OPENFILENAMEW ofn;
    ZeroMemory(&ofn, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = hWnd;
    ofn.lpstrFilter = L"可执行程序 (*.exe)\0*.exe\0所有文件 (*.*)\0*.*\0";
    ofn.lpstrFile = fileBuf;
    ofn.nMaxFile = kBufChars;
    ofn.Flags = OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR |
                OFN_ALLOWMULTISELECT | OFN_EXPLORER;
    if (GetOpenFileNameW(&ofn)) {
        BOOL anyAdded = FALSE;
        BOOL skippedSelf = FALSE;
        size_t firstLen = wcslen(fileBuf);
        EnterCriticalSection(&g_cfgCs);
        if (fileBuf[firstLen + 1] == L'\0') {
            /* Single file selected */
            const WCHAR *base = PathBaseNameW(fileBuf);
            if (_wcsicmp(base, g_selfExeName) == 0) {
                skippedSelf = TRUE;
            } else {
                RememberAppPath(base, fileBuf);
                BOOL ok = (g_activeAppTab == 1) ? ConfigAddBlockAppLocked(base) : ConfigAddAppLocked(base);
                if (ok) anyAdded = TRUE;
            }
        } else {
            /* Multiple files selected: dir\0file1.exe\0file2.exe\0\0 */
            const WCHAR *p = fileBuf + firstLen + 1;
            while (*p) {
                const WCHAR *base = PathBaseNameW(p);
                if (_wcsicmp(base, g_selfExeName) == 0) {
                    skippedSelf = TRUE;
                } else {
                    WCHAR fullPath[MAX_PATH];
                    _snwprintf(fullPath, _countof(fullPath), L"%s\\%s", fileBuf, p);
                    fullPath[_countof(fullPath) - 1] = L'\0';
                    RememberAppPath(base, fullPath);
                    BOOL ok = (g_activeAppTab == 1) ? ConfigAddBlockAppLocked(base) : ConfigAddAppLocked(base);
                    if (ok) anyAdded = TRUE;
                }
                p += wcslen(p) + 1;
            }
        }
        LeaveCriticalSection(&g_cfgCs);
        if (anyAdded) {
            SaveConfig();
            RefreshRuleLists();
        }
        if (skippedSelf && !anyAdded) {
            MessageBoxW(hWnd, L"不能添加 wififence 自身程序。", L"提示", MB_OK | MB_ICONWARNING);
        }
    }
    free(fileBuf);
}

static HWND MakeCtl(const WCHAR *cls, const WCHAR *text, DWORD style, DWORD exStyle,
                    int x, int y, int w, int h, HWND parent, int id, HFONT font) {
    HWND ctl = CreateWindowExW(exStyle, cls, text, WS_CHILD | WS_VISIBLE | style,
                               S(x), S(y), S(w), S(h), parent,
                               (HMENU)(UINT_PTR)id, g_hInst, NULL);
    if (ctl && font) SendMessageW(ctl, WM_SETFONT, (WPARAM)font, TRUE);
    return ctl;
}

static LRESULT CALLBACK MainWndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (g_uTaskbarCreated && msg == g_uTaskbarCreated) {
        g_trayAdded = FALSE;
        TrayAddOrUpdate(hWnd);
        return 0;
    }

    switch (msg) {
        case WM_CREATE: {
            g_hMainWnd = hWnd;
            /* Top status banner controls */
            g_hStatusLabel = MakeCtl(L"STATIC", L"● 守护启动中   |   正在检测网络状态...",
                                     SS_LEFT | SS_CENTERIMAGE, 0,
                                     30, 20, 540, 30, hWnd, IDC_STATUS_LABEL, g_hFontBold);
            g_hBtnToggle = MakeCtl(L"BUTTON", L"暂停守护", WS_TABSTOP | BS_PUSHBUTTON, 0,
                                   584, 21, 108, 30, hWnd, IDC_BTN_TOGGLE, g_hFontBody);

            /* Mode / Skin / Config toolbar */
            MakeCtl(L"STATIC", L"模式：", SS_LEFT | SS_CENTERIMAGE, 0,
                    20, 72, 40, 24, hWnd, 0, g_hFontBody);
            g_hComboMode = MakeCtl(L"COMBOBOX", NULL,
                                   WS_TABSTOP | CBS_DROPDOWNLIST | CBS_HASSTRINGS, 0,
                                   62, 71, 180, 120, hWnd, IDC_COMBO_MODE, g_hFontBody);
            SendMessageW(g_hComboMode, CB_ADDSTRING, 0, (LPARAM)L"启动程序时关闭WiFi");
            SendMessageW(g_hComboMode, CB_ADDSTRING, 0, (LPARAM)L"开启WiFi时禁止运行");
            SendMessageW(g_hComboMode, CB_ADDSTRING, 0, (LPARAM)L"同时启用两种模式");

            MakeCtl(L"STATIC", L"皮肤：", SS_LEFT | SS_CENTERIMAGE, 0,
                    252, 72, 40, 24, hWnd, 0, g_hFontBody);
            g_hComboTheme = MakeCtl(L"COMBOBOX", NULL,
                                    WS_TABSTOP | CBS_DROPDOWNLIST | CBS_HASSTRINGS, 0,
                                    294, 71, 94, 120, hWnd, IDC_COMBO_THEME, g_hFontBody);
            SendMessageW(g_hComboTheme, CB_ADDSTRING, 0, (LPARAM)L"跟随系统");
            SendMessageW(g_hComboTheme, CB_ADDSTRING, 0, (LPARAM)L"浅色");
            SendMessageW(g_hComboTheme, CB_ADDSTRING, 0, (LPARAM)L"深色");

            MakeCtl(L"BUTTON", L"导入配置", WS_TABSTOP | BS_PUSHBUTTON, 0,
                    454, 70, 76, 28, hWnd, IDC_BTN_CFG_IMPORT, g_hFontBody);
            MakeCtl(L"BUTTON", L"导出配置", WS_TABSTOP | BS_PUSHBUTTON, 0,
                    536, 70, 76, 28, hWnd, IDC_BTN_CFG_EXPORT, g_hFontBody);
            MakeCtl(L"BUTTON", L"保存位置...", WS_TABSTOP | BS_PUSHBUTTON, 0,
                    618, 70, 82, 28, hWnd, IDC_BTN_CFG_PATH, g_hFontBody);

            /* Left column: Wi-Fi list */
            MakeCtl(L"STATIC", L"监控的 Wi-Fi 列表（连接后生效）", SS_LEFT, 0,
                    20, 114, 320, 22, hWnd, 0, g_hFontBold);
            g_hListWifi = MakeCtl(L"LISTBOX", NULL,
                                  WS_VSCROLL | WS_TABSTOP | LBS_NOTIFY | LBS_NOINTEGRALHEIGHT | LBS_EXTENDEDSEL,
                                  WS_EX_CLIENTEDGE,
                                  20, 142, 326, 232, hWnd, IDC_LIST_WIFI, g_hFontBody);
            g_hEditWifi = MakeCtl(L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, WS_EX_CLIENTEDGE,
                                  20, 382, 248, 26, hWnd, IDC_EDIT_WIFI, g_hFontBody);
            SendMessageW(g_hEditWifi, EM_SETCUEBANNER, TRUE, (LPARAM)L"输入 Wi-Fi 名称 (SSID)...");
            g_origEditProcWifi = (WNDPROC)SetWindowLongPtrW(g_hEditWifi, GWLP_WNDPROC, (LONG_PTR)EditEnterProc);
            MakeCtl(L"BUTTON", L"添加", WS_TABSTOP | BS_PUSHBUTTON, 0,
                    274, 381, 72, 28, hWnd, IDC_BTN_WIFI_ADD, g_hFontBody);
            MakeCtl(L"BUTTON", L"扫描选择 Wi-Fi...", WS_TABSTOP | BS_PUSHBUTTON, 0,
                    20, 418, 166, 28, hWnd, IDC_BTN_WIFI_PICK, g_hFontBody);
            MakeCtl(L"BUTTON", L"删除选中", WS_TABSTOP | BS_PUSHBUTTON, 0,
                    194, 418, 152, 28, hWnd, IDC_BTN_WIFI_DEL, g_hFontBody);

            /* Right column: Dual-mode App list tabs */
            g_hBtnTabWifiOff = MakeCtl(L"BUTTON", L"● 启动程序时关闭WiFi (0)",
                                       WS_TABSTOP | BS_PUSHBUTTON, 0,
                                       374, 110, 160, 26, hWnd, IDC_BTN_TAB_WIFIOFF, g_hFontBody);
            g_hBtnTabBlock = MakeCtl(L"BUTTON", L"开启WiFi时禁止运行 (0)",
                                     WS_TABSTOP | BS_PUSHBUTTON, 0,
                                     540, 110, 160, 26, hWnd, IDC_BTN_TAB_BLOCK, g_hFontBody);
            EnsureMainAppImageList();
            g_hListApp = MakeCtl(WC_LISTVIEWW, NULL,
                                 WS_VSCROLL | WS_TABSTOP | LVS_REPORT | LVS_NOCOLUMNHEADER | LVS_SHOWSELALWAYS,
                                 WS_EX_CLIENTEDGE,
                                 374, 142, 326, 232, hWnd, IDC_LIST_APP, g_hFontBody);
            ListView_SetExtendedListViewStyle(g_hListApp,
                LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
            {
                LVCOLUMNW col;
                ZeroMemory(&col, sizeof(col));
                col.mask = LVCF_WIDTH;
                col.cx = S(300);
                ListView_InsertColumn(g_hListApp, 0, &col);
            }
            if (g_hAppImgList) {
                ListView_SetImageList(g_hListApp, g_hAppImgList, LVSIL_SMALL);
            }
            g_hEditApp = MakeCtl(L"EDIT", L"", WS_TABSTOP | ES_AUTOHSCROLL, WS_EX_CLIENTEDGE,
                                 374, 382, 248, 26, hWnd, IDC_EDIT_APP, g_hFontBody);
            g_origEditProcApp = (WNDPROC)SetWindowLongPtrW(g_hEditApp, GWLP_WNDPROC, (LONG_PTR)EditEnterProc);
            MakeCtl(L"BUTTON", L"添加", WS_TABSTOP | BS_PUSHBUTTON, 0,
                    628, 381, 72, 28, hWnd, IDC_BTN_APP_ADD, g_hFontBody);
            MakeCtl(L"BUTTON", L"运行中程序...", WS_TABSTOP | BS_PUSHBUTTON, 0,
                    374, 418, 114, 28, hWnd, IDC_BTN_APP_PICK, g_hFontBody);
            MakeCtl(L"BUTTON", L"浏览 .exe...", WS_TABSTOP | BS_PUSHBUTTON, 0,
                    494, 418, 104, 28, hWnd, IDC_BTN_APP_BROWSE, g_hFontBody);
            MakeCtl(L"BUTTON", L"删除选中", WS_TABSTOP | BS_PUSHBUTTON, 0,
                    604, 418, 96, 28, hWnd, IDC_BTN_APP_DEL, g_hFontBody);

            /* Bottom config path + checkboxes + exit */
            g_hLabelCfgPath = MakeCtl(L"STATIC", L"",
                                      SS_LEFT | SS_PATHELLIPSIS | SS_NOPREFIX, 0,
                                      20, 463, 680, 18, hWnd, IDC_LABEL_CFG_PATH, g_hFontBody);
            g_hChkAutoStart = MakeCtl(L"BUTTON", L"开机自动后台启动",
                                      WS_TABSTOP | BS_AUTOCHECKBOX, 0,
                                      20, 488, 150, 26, hWnd, IDC_CHK_AUTOSTART, g_hFontBody);
            g_hChkCloseTray = MakeCtl(L"BUTTON", L"点关闭按钮最小化到托盘",
                                      WS_TABSTOP | BS_AUTOCHECKBOX, 0,
                                      176, 488, 200, 26, hWnd, IDC_CHK_CLOSE_TRAY, g_hFontBody);
            MakeCtl(L"BUTTON", L"隐藏到托盘", WS_TABSTOP | BS_PUSHBUTTON, 0,
                    506, 487, 94, 29, hWnd, IDC_BTN_HIDE_TRAY, g_hFontBody);
            MakeCtl(L"BUTTON", L"完全退出", WS_TABSTOP | BS_PUSHBUTTON, 0,
                    606, 487, 94, 29, hWnd, IDC_BTN_EXIT, g_hFontBody);

            RefreshRuleLists();
            ApplyThemeToWindow(hWnd);
            return 0;
        }
        case WM_SETTINGCHANGE: {
            if (lParam && _wcsicmp((LPCWSTR)lParam, L"ImmersiveColorSet") == 0) {
                EnterCriticalSection(&g_cfgCs);
                int t = g_cfg.theme;
                LeaveCriticalSection(&g_cfgCs);
                if (t == THEME_SYSTEM) ApplyAppTheme();
            }
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hWnd, &ps);
            RECT rc;
            GetClientRect(hWnd, &rc);
            FillRect(hdc, &rc, g_hBrushBg);

            /* Status header card */
            RECT card = {S(18), S(12), rc.right - S(18), S(60)};
            HPEN pen = CreatePen(PS_SOLID, 1, g_th.border);
            HGDIOBJ oldPen = SelectObject(hdc, pen);
            HGDIOBJ oldBr = SelectObject(hdc, g_hBrushCard);
            RoundRect(hdc, card.left, card.top, card.right, card.bottom, S(8), S(8));
            SelectObject(hdc, oldBr);

            /* Subtle horizontal divider above bottom bar */
            MoveToEx(hdc, S(18), S(456), NULL);
            LineTo(hdc, rc.right - S(18), S(456));

            SelectObject(hdc, oldPen);
            DeleteObject(pen);
            EndPaint(hWnd, &ps);
            return 0;
        }
        case WM_CTLCOLORSTATIC: {
            HDC hdc = (HDC)wParam;
            HWND hCtl = (HWND)lParam;
            int id = GetDlgCtrlID(hCtl);
            SetBkMode(hdc, TRANSPARENT);
            if (id == IDC_STATUS_LABEL) {
                SetTextColor(hdc, g_th.textPrimary);
                return (LRESULT)g_hBrushCard;
            }
            if (id == IDC_LABEL_CFG_PATH) {
                SetTextColor(hdc, g_th.textMuted);
                return (LRESULT)g_hBrushBg;
            }
            SetTextColor(hdc, g_th.textSecondary);
            return (LRESULT)g_hBrushBg;
        }
        case WM_CTLCOLORBTN: {
            HDC hdc = (HDC)wParam;
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, g_th.textSecondary);
            return (LRESULT)g_hBrushBg;
        }
        case WM_CTLCOLOREDIT:
        case WM_CTLCOLORLISTBOX: {
            HDC hdc = (HDC)wParam;
            SetTextColor(hdc, g_th.textPrimary);
            SetBkColor(hdc, g_th.inputBg);
            return (LRESULT)g_hBrushInput;
        }
        case WM_NOTIFY: {
            NMHDR *hdr = (NMHDR *)lParam;
            if (hdr && hdr->idFrom == IDC_LIST_APP && hdr->code == LVN_KEYDOWN) {
                NMLVKEYDOWN *pkd = (NMLVKEYDOWN *)lParam;
                if (pkd->wVKey == VK_DELETE) {
                    DeleteSelectedApp();
                    return 0;
                }
            }
            break;
        }
        case WM_VKEYTOITEM: {
            if (LOWORD(wParam) == VK_DELETE) {
                HWND hList = (HWND)lParam;
                if (hList == g_hListWifi) { DeleteSelectedWifi(); return -2; }
            }
            return -1;
        }
        case WM_COMMAND: {
            int id = LOWORD(wParam);
            switch (id) {
                case IDC_COMBO_MODE:
                    if (HIWORD(wParam) == CBN_SELCHANGE) {
                        int sel = (int)SendMessageW(g_hComboMode, CB_GETCURSEL, 0, 0);
                        if (sel >= MODE_WIFI_OFF && sel <= MODE_BOTH) {
                            EnterCriticalSection(&g_cfgCs);
                            g_cfg.mode = sel;
                            LeaveCriticalSection(&g_cfgCs);
                            if (sel == MODE_WIFI_OFF) g_activeAppTab = 0;
                            else if (sel == MODE_BLOCK_APP) g_activeAppTab = 1;
                            SaveConfig();
                            RefreshRuleLists();
                        }
                    }
                    return 0;
                case IDC_COMBO_THEME:
                    if (HIWORD(wParam) == CBN_SELCHANGE) {
                        int sel = (int)SendMessageW(g_hComboTheme, CB_GETCURSEL, 0, 0);
                        if (sel >= THEME_SYSTEM && sel <= THEME_DARK) {
                            EnterCriticalSection(&g_cfgCs);
                            g_cfg.theme = sel;
                            LeaveCriticalSection(&g_cfgCs);
                            SaveConfig();
                            ApplyAppTheme();
                        }
                    }
                    return 0;
                case IDC_BTN_CFG_IMPORT:
                    ImportConfigDialog(hWnd);
                    return 0;
                case IDC_BTN_CFG_EXPORT:
                    ExportConfigDialog(hWnd);
                    return 0;
                case IDC_BTN_CFG_PATH:
                    ChangeConfigPathDialog(hWnd);
                    return 0;
                case IDC_BTN_TAB_WIFIOFF:
                    g_activeAppTab = 0;
                    RefreshRuleLists();
                    return 0;
                case IDC_BTN_TAB_BLOCK:
                    g_activeAppTab = 1;
                    RefreshRuleLists();
                    return 0;
                case IDC_BTN_TOGGLE:
                case IDM_TRAY_TOGGLE:
                    EnterCriticalSection(&g_cfgCs);
                    g_cfg.enabled = !g_cfg.enabled;
                    LeaveCriticalSection(&g_cfgCs);
                    SaveConfig();
                    RefreshRuleLists();
                    return 0;
                case IDC_BTN_WIFI_ADD:
                    AddWifiFromEdit(hWnd);
                    return 0;
                case IDC_BTN_WIFI_PICK: {
                    NameList *picked = (NameList *)calloc(1, sizeof(NameList));
                    if (picked) {
                        int cnt = RunPickerDialog(hWnd, FALSE, picked);
                        if (cnt > 0) {
                            BOOL anyAdded = FALSE;
                            EnterCriticalSection(&g_cfgCs);
                            for (int i = 0; i < cnt; i++) {
                                if (ConfigAddWifiLocked(picked->items[i])) anyAdded = TRUE;
                            }
                            LeaveCriticalSection(&g_cfgCs);
                            if (anyAdded) { SaveConfig(); RefreshRuleLists(); }
                        }
                        free(picked);
                    }
                    return 0;
                }
                case IDC_BTN_WIFI_DEL:
                    DeleteSelectedWifi();
                    return 0;
                case IDC_BTN_APP_ADD:
                    AddAppFromEdit(hWnd);
                    return 0;
                case IDC_BTN_APP_PICK: {
                    NameList *picked = (NameList *)calloc(1, sizeof(NameList));
                    if (picked) {
                        int cnt = RunPickerDialog(hWnd, TRUE, picked);
                        if (cnt > 0) {
                            BOOL anyAdded = FALSE;
                            EnterCriticalSection(&g_cfgCs);
                            for (int i = 0; i < cnt; i++) {
                                BOOL ok = (g_activeAppTab == 1) ?
                                    ConfigAddBlockAppLocked(picked->items[i]) :
                                    ConfigAddAppLocked(picked->items[i]);
                                if (ok) anyAdded = TRUE;
                            }
                            LeaveCriticalSection(&g_cfgCs);
                            if (anyAdded) { SaveConfig(); RefreshRuleLists(); }
                        }
                        free(picked);
                    }
                    return 0;
                }
                case IDC_BTN_APP_BROWSE:
                    BrowseAppExe(hWnd);
                    return 0;
                case IDC_BTN_APP_DEL:
                    DeleteSelectedApp();
                    return 0;
                case IDC_CHK_AUTOSTART:
                    if (!g_customConfig) {
                        BOOL checked = (SendMessageW(g_hChkAutoStart, BM_GETCHECK, 0, 0) == BST_CHECKED);
                        SetAutoStartEnabled(checked);
                    }
                    return 0;
                case IDC_CHK_CLOSE_TRAY:
                    EnterCriticalSection(&g_cfgCs);
                    g_cfg.minimizeToTray = (SendMessageW(g_hChkCloseTray, BM_GETCHECK, 0, 0) == BST_CHECKED);
                    LeaveCriticalSection(&g_cfgCs);
                    SaveConfig();
                    return 0;
                case IDC_BTN_HIDE_TRAY:
                    ShowWindow(hWnd, SW_HIDE);
                    return 0;
                case IDM_TRAY_OPEN:
                    ShowMainWindow(hWnd);
                    return 0;
                case IDC_BTN_EXIT:
                case IDM_TRAY_EXIT:
                    g_exiting = TRUE;
                    DestroyWindow(hWnd);
                    return 0;
            }
            break;
        }
        case WM_APP_TRAY: {
            UINT ev = (UINT)lParam;
            if (ev == WM_LBUTTONUP || ev == WM_LBUTTONDBLCLK) {
                ShowMainWindow(hWnd);
            } else if (ev == WM_RBUTTONUP || ev == WM_CONTEXTMENU) {
                ShowTrayMenu(hWnd);
            }
            return 0;
        }
        case WM_APP_SHOW_WINDOW:
            ShowMainWindow(hWnd);
            return 0;
        case WM_APP_STATUS_UPDATE: {
            StatusSnapshot *snap = (StatusSnapshot *)lParam;
            if (snap) {
                ApplyStatusSnapshot(snap);
                free(snap);
            }
            return 0;
        }
        case WM_APP_TRIGGER_ALERT: {
            AlertPayload *ap = (AlertPayload *)lParam;
            if (ap) {
                ShowAlertPopup(ap);
                free(ap);
            }
            return 0;
        }
        case WM_CLOSE: {
            EnterCriticalSection(&g_cfgCs);
            BOOL mtt = g_cfg.minimizeToTray;
            LeaveCriticalSection(&g_cfgCs);
            if (!g_exiting && mtt) {
                ShowWindow(hWnd, SW_HIDE);
                return 0;
            }
            DestroyWindow(hWnd);
            return 0;
        }
        case WM_DESTROY:
            if (g_hAlertWnd && IsWindow(g_hAlertWnd)) {
                DestroyWindow(g_hAlertWnd);
                g_hAlertWnd = NULL;
            }
            if (g_hListApp) ListView_SetImageList(g_hListApp, NULL, LVSIL_SMALL);
            if (g_hAppImgList) {
                ImageList_Destroy(g_hAppImgList);
                g_hAppImgList = NULL;
            }
            TrayRemove(hWnd);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

/* --------------------------------------------------------------------------
 * Entry point
 * -------------------------------------------------------------------------- */
int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, LPWSTR lpCmdLine, int nCmdShow) {
    (void)hPrevInstance;
    (void)lpCmdLine;
    g_hInst = hInstance;

    WCHAR selfPath[MAX_PATH] = {0};
    GetModuleFileNameW(NULL, selfPath, MAX_PATH);
    wcsncpy(g_selfExeName, PathBaseNameW(selfPath), MAX_PATH - 1);

    /* Parse CLI arguments */
    BOOL startMinimized = FALSE;
    WCHAR selfTestPath[MAX_PATH] = {0};
    int argc = 0;
    LPWSTR *argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv) {
        for (int i = 1; i < argc; i++) {
            if (_wcsicmp(argv[i], L"--minimized") == 0) {
                startMinimized = TRUE;
            } else if (_wcsicmp(argv[i], L"--config") == 0 && i + 1 < argc) {
                wcsncpy(g_configPath, argv[++i], MAX_PATH - 1);
                g_customConfig = TRUE;
            } else if (_wcsicmp(argv[i], L"--mock-ssid") == 0 && i + 1 < argc) {
                WifiSetMockSsid(argv[++i]);
            } else if (_wcsicmp(argv[i], L"--self-test") == 0 && i + 1 < argc) {
                wcsncpy(selfTestPath, argv[++i], MAX_PATH - 1);
            }
        }
        LocalFree(argv);
    }

    if (selfTestPath[0]) {
        return WifiRunSelfTest(selfTestPath);
    }

    /* Single-instance check (skipped when using an isolated --config for tests) */
    HANDLE hMutex = NULL;
    if (!g_customConfig) {
        hMutex = CreateMutexW(NULL, TRUE, kMutexName);
        if (hMutex && GetLastError() == ERROR_ALREADY_EXISTS) {
            HWND hPrev = FindWindowW(kMainClass, NULL);
            if (hPrev) PostMessageW(hPrev, WM_APP_SHOW_WINDOW, 0, 0);
            CloseHandle(hMutex);
            return 0;
        }
    }

    INITCOMMONCONTROLSEX icc = {sizeof(icc), ICC_STANDARD_CLASSES | ICC_WIN95_CLASSES | ICC_LISTVIEW_CLASSES};
    InitCommonControlsEx(&icc);
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);

    InitializeCriticalSection(&g_cfgCs);
    WifiCoreInit();
    LoadConfig();

    g_dpi = (int)GetCurrentDpi(NULL);
    CreateUiFonts();
    RefreshThemePalette(g_cfg.theme);
    g_hIconBig = (HICON)LoadImageW(g_hInst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON,
                                   GetSystemMetrics(SM_CXICON), GetSystemMetrics(SM_CYICON), 0);
    g_hIconSmall = (HICON)LoadImageW(g_hInst, MAKEINTRESOURCEW(IDI_APP_ICON), IMAGE_ICON,
                                     GetSystemMetrics(SM_CXSMICON), GetSystemMetrics(SM_CYSMICON), 0);
    g_uTaskbarCreated = RegisterWindowMessageW(L"TaskbarCreated");

    WNDCLASSEXW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.hInstance = g_hInst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hIcon = g_hIconBig;
    wc.hIconSm = g_hIconSmall;
    wc.hbrBackground = g_hBrushBg;

    wc.lpfnWndProc = MainWndProc;
    wc.lpszClassName = kMainClass;
    RegisterClassExW(&wc);

    wc.lpfnWndProc = AlertWndProc;
    wc.lpszClassName = kAlertClass;
    wc.hbrBackground = g_hBrushCard;
    RegisterClassExW(&wc);

    wc.lpfnWndProc = PickerWndProc;
    wc.lpszClassName = kPickerClass;
    wc.hbrBackground = g_hBrushBg;
    RegisterClassExW(&wc);

    /* Create main window centered on work area */
    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT wr = {0, 0, S(720), S(528)};
    AdjustWindowRectEx(&wr, style, FALSE, 0);
    int w = wr.right - wr.left;
    int h = wr.bottom - wr.top;
    RECT work;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &work, 0);
    int x = work.left + (work.right - work.left - w) / 2;
    int y = work.top + (work.bottom - work.top - h) / 2;

    HWND hMain = CreateWindowExW(0, kMainClass, L"wififence - Wi-Fi 应用守护",
                                 style, x, y, w, h, NULL, NULL, g_hInst, NULL);
    if (!hMain) return 1;

    g_hWakeEvent = CreateEventW(NULL, FALSE, FALSE, NULL);
    g_hStopEvent = CreateEventW(NULL, TRUE, FALSE, NULL);
    g_hWorkerThread = (HANDLE)_beginthreadex(NULL, 0, MonitorWorkerProc, NULL, 0, NULL);

    if (!startMinimized) {
        ShowWindow(hMain, nCmdShow == SW_HIDE ? SW_SHOW : nCmdShow);
        UpdateWindow(hMain);
    }

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }

    /* Clean shutdown */
    InterlockedExchange(&g_stopFlag, 1);
    if (g_hStopEvent) SetEvent(g_hStopEvent);
    if (g_hWakeEvent) SetEvent(g_hWakeEvent);
    if (g_hWorkerThread) {
        WaitForSingleObject(g_hWorkerThread, 3000);
        CloseHandle(g_hWorkerThread);
    }
    if (g_hWakeEvent) CloseHandle(g_hWakeEvent);
    if (g_hStopEvent) CloseHandle(g_hStopEvent);

    WifiCoreShutdown();
    DeleteCriticalSection(&g_cfgCs);

    if (g_hFontBody) DeleteObject(g_hFontBody);
    if (g_hFontBold) DeleteObject(g_hFontBold);
    if (g_hFontTitle) DeleteObject(g_hFontTitle);
    if (g_hBrushBg) DeleteObject(g_hBrushBg);
    if (g_hBrushCard) DeleteObject(g_hBrushCard);
    if (g_hBrushInput) DeleteObject(g_hBrushInput);
    if (g_hBrushAlertBar) DeleteObject(g_hBrushAlertBar);
    if (g_hIconBig) DestroyIcon(g_hIconBig);
    if (g_hIconSmall) DestroyIcon(g_hIconSmall);

    CoUninitialize();
    if (hMutex) CloseHandle(hMutex);
    return 0;
}
