#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef COBJMACROS
#define COBJMACROS
#endif

#include <winsock2.h>
#include <ws2tcpip.h>
#include <windows.h>
#include <objbase.h>
#include <oleauto.h>
#include <iphlpapi.h>
#include <tlhelp32.h>
#include <wchar.h>
#include <wctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "wifi_core.h"

/* --------------------------------------------------------------------------
 * Minimal self-contained WLAN API ABI definitions (loaded dynamically from
 * wlanapi.dll so wififence.exe has ZERO static dependency on wlanapi.dll).
 * -------------------------------------------------------------------------- */
#define WG_DOT11_SSID_MAX_LENGTH 32
#define WG_WLAN_MAX_NAME_LENGTH 256
#define WG_WLAN_MAX_PHY_INDEX 64
#define WG_WLAN_NOTIFICATION_SOURCE_ACM 0x00000008UL
#define WG_WLAN_INTF_OPCODE_RADIO_STATE 6
#define WG_WLAN_INTF_OPCODE_CURRENT_CONNECTION 7
#define WG_WLAN_INTERFACE_STATE_CONNECTED 1
#define WG_DOT11_RADIO_STATE_ON 1
#define WG_DOT11_RADIO_STATE_OFF 2
#define WG_IF_TYPE_IEEE80211 71
#define WG_WLAN_MAX_PHY_TYPE_NUMBER 8
#define WG_WLAN_AVAILABLE_NETWORK_CONNECTED   0x00000001UL
#define WG_WLAN_AVAILABLE_NETWORK_HAS_PROFILE 0x00000002UL
#define WG_WLAN_ACM_SCAN_COMPLETE     7UL
#define WG_WLAN_ACM_SCAN_FAIL         8UL
#define WG_WLAN_ACM_SCAN_LIST_REFRESH 26UL

typedef struct WG_WLAN_INTERFACE_INFO {
    GUID InterfaceGuid;
    WCHAR strInterfaceDescription[WG_WLAN_MAX_NAME_LENGTH];
    DWORD isState;
} WG_WLAN_INTERFACE_INFO;

typedef struct WG_WLAN_INTERFACE_INFO_LIST {
    DWORD dwNumberOfItems;
    DWORD dwIndex;
    WG_WLAN_INTERFACE_INFO InterfaceInfo[1];
} WG_WLAN_INTERFACE_INFO_LIST;

typedef struct WG_DOT11_SSID {
    ULONG uSSIDLength;
    UCHAR ucSSID[WG_DOT11_SSID_MAX_LENGTH];
} WG_DOT11_SSID;

typedef struct WG_WLAN_ASSOCIATION_ATTRIBUTES {
    WG_DOT11_SSID dot11Ssid;
    DWORD dot11BssType;
    UCHAR dot11Bssid[6];
    DWORD dot11PhyType;
    ULONG uDot11PhyIndex;
    ULONG wlanSignalQuality;
    ULONG ulRxRate;
    ULONG ulTxRate;
} WG_WLAN_ASSOCIATION_ATTRIBUTES;

typedef struct WG_WLAN_SECURITY_ATTRIBUTES {
    BOOL bSecurityEnabled;
    BOOL bOneXEnabled;
    DWORD dot11AuthAlgorithm;
    DWORD dot11CipherAlgorithm;
} WG_WLAN_SECURITY_ATTRIBUTES;

typedef struct WG_WLAN_CONNECTION_ATTRIBUTES {
    DWORD isState;
    DWORD wlanConnectionMode;
    WCHAR strProfileName[WG_WLAN_MAX_NAME_LENGTH];
    WG_WLAN_ASSOCIATION_ATTRIBUTES wlanAssociationAttributes;
    WG_WLAN_SECURITY_ATTRIBUTES wlanSecurityAttributes;
} WG_WLAN_CONNECTION_ATTRIBUTES;

typedef struct WG_WLAN_PHY_RADIO_STATE {
    DWORD dwPhyIndex;
    DWORD dot11SoftwareRadioState;
    DWORD dot11HardwareRadioState;
} WG_WLAN_PHY_RADIO_STATE;

typedef struct WG_WLAN_RADIO_STATE {
    DWORD dwNumberOfPhys;
    WG_WLAN_PHY_RADIO_STATE PhyRadioState[WG_WLAN_MAX_PHY_INDEX];
} WG_WLAN_RADIO_STATE;

typedef struct WG_WLAN_PROFILE_INFO {
    WCHAR strProfileName[WG_WLAN_MAX_NAME_LENGTH];
    DWORD dwFlags;
} WG_WLAN_PROFILE_INFO;

typedef struct WG_WLAN_PROFILE_INFO_LIST {
    DWORD dwNumberOfItems;
    DWORD dwIndex;
    WG_WLAN_PROFILE_INFO ProfileInfo[1];
} WG_WLAN_PROFILE_INFO_LIST;

typedef struct WG_WLAN_AVAILABLE_NETWORK {
    WCHAR strProfileName[WG_WLAN_MAX_NAME_LENGTH];
    WG_DOT11_SSID dot11Ssid;
    DWORD dot11BssType;
    ULONG uNumberOfBssids;
    BOOL bNetworkConnectable;
    DWORD wlanNotConnectableReason;
    ULONG uNumberOfPhyTypes;
    DWORD dot11PhyTypes[WG_WLAN_MAX_PHY_TYPE_NUMBER];
    BOOL bMorePhyTypes;
    ULONG wlanSignalQuality;
    BOOL bSecurityEnabled;
    DWORD dot11DefaultAuthAlgorithm;
    DWORD dot11DefaultCipherAlgorithm;
    DWORD dwFlags;
    DWORD dwReserved;
} WG_WLAN_AVAILABLE_NETWORK;

_Static_assert(sizeof(WG_WLAN_AVAILABLE_NETWORK) == 628, "WLAN_AVAILABLE_NETWORK ABI mismatch");

typedef struct WG_WLAN_AVAILABLE_NETWORK_LIST {
    DWORD dwNumberOfItems;
    DWORD dwIndex;
    WG_WLAN_AVAILABLE_NETWORK Network[1];
} WG_WLAN_AVAILABLE_NETWORK_LIST;

typedef struct WG_WLAN_NOTIFICATION_DATA {
    DWORD NotificationSource;
    DWORD NotificationCode;
    GUID InterfaceGuid;
    DWORD dwDataSize;
    PVOID pData;
} WG_WLAN_NOTIFICATION_DATA;

typedef VOID (WINAPI *WG_WLAN_NOTIFICATION_CALLBACK)(
    WG_WLAN_NOTIFICATION_DATA *pData, PVOID pContext);

typedef DWORD (WINAPI *PFN_WlanOpenHandle)(
    DWORD dwClientVersion, PVOID pReserved, PDWORD pdwNegotiatedVersion, PHANDLE phClientHandle);
typedef DWORD (WINAPI *PFN_WlanCloseHandle)(HANDLE hClientHandle, PVOID pReserved);
typedef DWORD (WINAPI *PFN_WlanEnumInterfaces)(
    HANDLE hClientHandle, PVOID pReserved, WG_WLAN_INTERFACE_INFO_LIST **ppInterfaceList);
typedef DWORD (WINAPI *PFN_WlanQueryInterface)(
    HANDLE hClientHandle, const GUID *pInterfaceGuid, DWORD OpCode, PVOID pReserved,
    PDWORD pdwDataSize, PVOID *ppData, DWORD *pWlanOpcodeValueType);
typedef DWORD (WINAPI *PFN_WlanSetInterface)(
    HANDLE hClientHandle, const GUID *pInterfaceGuid, DWORD OpCode, DWORD dwDataSize,
    const PVOID pData, PVOID pReserved);
typedef DWORD (WINAPI *PFN_WlanGetProfileList)(
    HANDLE hClientHandle, const GUID *pInterfaceGuid, PVOID pReserved,
    WG_WLAN_PROFILE_INFO_LIST **ppProfileList);
typedef DWORD (WINAPI *PFN_WlanScan)(
    HANDLE hClientHandle, const GUID *pInterfaceGuid,
    const WG_DOT11_SSID *pDot11Ssid, const void *pIeData, PVOID pReserved);
typedef DWORD (WINAPI *PFN_WlanGetAvailableNetworkList)(
    HANDLE hClientHandle, const GUID *pInterfaceGuid, DWORD dwFlags,
    PVOID pReserved, WG_WLAN_AVAILABLE_NETWORK_LIST **ppAvailableNetworkList);
typedef DWORD (WINAPI *PFN_WlanRegisterNotification)(
    HANDLE hClientHandle, DWORD dwNotifSource, BOOL bIgnoreDuplicate,
    WG_WLAN_NOTIFICATION_CALLBACK funcCallback, PVOID pCallbackContext,
    PVOID pReserved, PDWORD pdwPrevNotifSource);
typedef VOID (WINAPI *PFN_WlanFreeMemory)(PVOID pMemory);

/* Dynamic combase.dll WinRT entry points */
typedef VOID *WG_HSTRING;
typedef HRESULT (WINAPI *PFN_RoInitialize)(INT initType);
typedef HRESULT (WINAPI *PFN_RoGetActivationFactory)(WG_HSTRING activatableClassId, REFIID iid, void **factory);
typedef HRESULT (WINAPI *PFN_WindowsCreateString)(LPCWSTR sourceString, UINT32 length, WG_HSTRING *string);
typedef HRESULT (WINAPI *PFN_WindowsDeleteString)(WG_HSTRING string);

/* Dynamic NotifyIpInterfaceChange (iphlpapi.dll) */
typedef VOID (NETIOAPI_API_ *WG_PIPINTERFACE_CHANGE_CALLBACK)(
    PVOID CallerContext, PMIB_IPINTERFACE_ROW Row, MIB_NOTIFICATION_TYPE NotificationType);
typedef DWORD (WINAPI *PFN_NotifyIpInterfaceChange)(
    ADDRESS_FAMILY Family, WG_PIPINTERFACE_CHANGE_CALLBACK Callback,
    PVOID CallerContext, BOOLEAN InitialNotification, HANDLE *NotificationHandle);
typedef DWORD (WINAPI *PFN_CancelMibChangeNotify2)(HANDLE NotificationHandle);

/* --------------------------------------------------------------------------
 * Minimal COM vtable declarations for INetworkListManager (no location needed)
 * -------------------------------------------------------------------------- */
static const CLSID WG_CLSID_NetworkListManager =
    {0xDCB00C01, 0x570F, 0x4A9B, {0x8D, 0x69, 0x19, 0x9F, 0xDB, 0xA5, 0x72, 0x3B}};
static const IID WG_IID_INetworkListManager =
    {0xDCB00000, 0x570F, 0x4A9B, {0x8D, 0x69, 0x19, 0x9F, 0xDB, 0xA5, 0x72, 0x3B}};
static const IID WG_IID_INetwork =
    {0xDCB00002, 0x570F, 0x4A9B, {0x8D, 0x69, 0x19, 0x9F, 0xDB, 0xA5, 0x72, 0x3B}};
static const IID WG_IID_INetworkConnection =
    {0xDCB00005, 0x570F, 0x4A9B, {0x8D, 0x69, 0x19, 0x9F, 0xDB, 0xA5, 0x72, 0x3B}};

typedef struct WgINetwork VgINetwork;
typedef struct WgINetworkVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(void *This, REFIID riid, void **ppv);
    ULONG   (STDMETHODCALLTYPE *AddRef)(void *This);
    ULONG   (STDMETHODCALLTYPE *Release)(void *This);
    HRESULT (STDMETHODCALLTYPE *GetTypeInfoCount)(void *This, UINT *pctinfo);
    HRESULT (STDMETHODCALLTYPE *GetTypeInfo)(void *This, UINT iTInfo, LCID lcid, void **ppTInfo);
    HRESULT (STDMETHODCALLTYPE *GetIDsOfNames)(void *This, REFIID riid, LPOLESTR *rgszNames, UINT cNames, LCID lcid, DISPID *rgDispId);
    HRESULT (STDMETHODCALLTYPE *Invoke)(void *This, DISPID dispId, REFIID riid, LCID lcid, WORD wFlags, DISPPARAMS *pDispParams, VARIANT *pVarResult, EXCEPINFO *pExcepInfo, UINT *puArgErr);
    HRESULT (STDMETHODCALLTYPE *GetName)(void *This, BSTR *pszNetworkName);
    HRESULT (STDMETHODCALLTYPE *SetName)(void *This, BSTR szNetworkNewName);
    HRESULT (STDMETHODCALLTYPE *GetDescription)(void *This, BSTR *pszDescription);
} WgINetworkVtbl;
struct WgINetwork { WgINetworkVtbl *lpVtbl; };

typedef struct WgINetworkConnection {
    struct WgINetworkConnectionVtbl *lpVtbl;
} WgINetworkConnection;
typedef struct WgINetworkConnectionVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(void *This, REFIID riid, void **ppv);
    ULONG   (STDMETHODCALLTYPE *AddRef)(void *This);
    ULONG   (STDMETHODCALLTYPE *Release)(void *This);
    HRESULT (STDMETHODCALLTYPE *GetTypeInfoCount)(void *This, UINT *pctinfo);
    HRESULT (STDMETHODCALLTYPE *GetTypeInfo)(void *This, UINT iTInfo, LCID lcid, void **ppTInfo);
    HRESULT (STDMETHODCALLTYPE *GetIDsOfNames)(void *This, REFIID riid, LPOLESTR *rgszNames, UINT cNames, LCID lcid, DISPID *rgDispId);
    HRESULT (STDMETHODCALLTYPE *Invoke)(void *This, DISPID dispId, REFIID riid, LCID lcid, WORD wFlags, DISPPARAMS *pDispParams, VARIANT *pVarResult, EXCEPINFO *pExcepInfo, UINT *puArgErr);
    HRESULT (STDMETHODCALLTYPE *GetNetwork)(void *This, VgINetwork **ppNetwork);
    HRESULT (STDMETHODCALLTYPE *get_IsConnectedToInternet)(void *This, VARIANT_BOOL *pbIsConnected);
    HRESULT (STDMETHODCALLTYPE *get_IsConnected)(void *This, VARIANT_BOOL *pbIsConnected);
    HRESULT (STDMETHODCALLTYPE *GetConnectivity)(void *This, DWORD *pConnectivity);
    HRESULT (STDMETHODCALLTYPE *GetConnectionId)(void *This, GUID *pgdConnectionId);
    HRESULT (STDMETHODCALLTYPE *GetAdapterId)(void *This, GUID *pgdAdapterId);
    HRESULT (STDMETHODCALLTYPE *GetDomainType)(void *This, DWORD *pDomainType);
} WgINetworkConnectionVtbl;

typedef struct WgIEnumUnknown {
    struct WgIEnumUnknownVtbl *lpVtbl;
} WgIEnumUnknown;
typedef struct WgIEnumUnknownVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(void *This, REFIID riid, void **ppv);
    ULONG   (STDMETHODCALLTYPE *AddRef)(void *This);
    ULONG   (STDMETHODCALLTYPE *Release)(void *This);
    HRESULT (STDMETHODCALLTYPE *GetTypeInfoCount)(void *This, UINT *pctinfo);
    HRESULT (STDMETHODCALLTYPE *GetTypeInfo)(void *This, UINT iTInfo, LCID lcid, void **ppTInfo);
    HRESULT (STDMETHODCALLTYPE *GetIDsOfNames)(void *This, REFIID riid, LPOLESTR *rgszNames, UINT cNames, LCID lcid, DISPID *rgDispId);
    HRESULT (STDMETHODCALLTYPE *Invoke)(void *This, DISPID dispId, REFIID riid, LCID lcid, WORD wFlags, DISPPARAMS *pDispParams, VARIANT *pVarResult, EXCEPINFO *pExcepInfo, UINT *puArgErr);
    HRESULT (STDMETHODCALLTYPE *get__NewEnum)(void *This, IUnknown **ppEnumVar);
    HRESULT (STDMETHODCALLTYPE *Next)(void *This, ULONG celt, void **rgelt, ULONG *pceltFetched);
} WgIEnumUnknownVtbl;

typedef struct WgINetworkListManager {
    struct WgINetworkListManagerVtbl *lpVtbl;
} WgINetworkListManager;
typedef struct WgINetworkListManagerVtbl {
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(void *This, REFIID riid, void **ppv);
    ULONG   (STDMETHODCALLTYPE *AddRef)(void *This);
    ULONG   (STDMETHODCALLTYPE *Release)(void *This);
    HRESULT (STDMETHODCALLTYPE *GetTypeInfoCount)(void *This, UINT *pctinfo);
    HRESULT (STDMETHODCALLTYPE *GetTypeInfo)(void *This, UINT iTInfo, LCID lcid, void **ppTInfo);
    HRESULT (STDMETHODCALLTYPE *GetIDsOfNames)(void *This, REFIID riid, LPOLESTR *rgszNames, UINT cNames, LCID lcid, DISPID *rgDispId);
    HRESULT (STDMETHODCALLTYPE *Invoke)(void *This, DISPID dispId, REFIID riid, LCID lcid, WORD wFlags, DISPPARAMS *pDispParams, VARIANT *pVarResult, EXCEPINFO *pExcepInfo, UINT *puArgErr);
    HRESULT (STDMETHODCALLTYPE *GetNetworks)(void *This, DWORD Flags, WgIEnumUnknown **ppEnumNetwork);
    HRESULT (STDMETHODCALLTYPE *GetNetwork)(void *This, GUID gdNetworkId, VgINetwork **ppNetwork);
    HRESULT (STDMETHODCALLTYPE *GetNetworkConnections)(void *This, WgIEnumUnknown **ppEnum);
} WgINetworkListManagerVtbl;

/* --------------------------------------------------------------------------
 * Exact verified WinRT GUIDs & C vtables for Windows.Devices.Radios.Radio
 * -------------------------------------------------------------------------- */
static const IID WG_IID_IAsyncInfo =
    {0x00000036, 0x0000, 0x0000, {0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46}};
static const IID WG_IID_IRadioStatics =
    {0x5FB6A12E, 0x67CB, 0x46AE, {0xAA, 0xE9, 0x65, 0x91, 0x9F, 0x86, 0xEF, 0xF4}};
static const IID WG_IID_IRadio =
    {0x252118DF, 0xB33E, 0x416A, {0x87, 0x5F, 0x1C, 0xF3, 0x8A, 0xE2, 0xD8, 0x3E}};

/* IInspectable base header (6 slots) */
#define IINSPECTABLE_SLOTS \
    HRESULT (STDMETHODCALLTYPE *QueryInterface)(void *This, REFIID riid, void **ppv); \
    ULONG   (STDMETHODCALLTYPE *AddRef)(void *This); \
    ULONG   (STDMETHODCALLTYPE *Release)(void *This); \
    HRESULT (STDMETHODCALLTYPE *GetIids)(void *This, ULONG *iidCount, IID **iids); \
    HRESULT (STDMETHODCALLTYPE *GetRuntimeClassName)(void *This, WG_HSTRING *className); \
    HRESULT (STDMETHODCALLTYPE *GetTrustLevel)(void *This, INT32 *trustLevel)

typedef struct WgIAsyncInfo {
    struct {
        IINSPECTABLE_SLOTS;
        HRESULT (STDMETHODCALLTYPE *get_Id)(void *This, UINT32 *id);
        HRESULT (STDMETHODCALLTYPE *get_Status)(void *This, INT32 *status);
        HRESULT (STDMETHODCALLTYPE *get_ErrorCode)(void *This, HRESULT *errCode);
        HRESULT (STDMETHODCALLTYPE *Cancel)(void *This);
        HRESULT (STDMETHODCALLTYPE *Close)(void *This);
    } *lpVtbl;
} WgIAsyncInfo;

typedef struct WgIAsyncOp {
    struct {
        IINSPECTABLE_SLOTS;
        HRESULT (STDMETHODCALLTYPE *put_Completed)(void *This, void *handler);
        HRESULT (STDMETHODCALLTYPE *get_Completed)(void *This, void **handler);
        HRESULT (STDMETHODCALLTYPE *GetResults)(void *This, void *outResult);
    } *lpVtbl;
} WgIAsyncOp;

typedef struct WgIVectorView {
    struct {
        IINSPECTABLE_SLOTS;
        HRESULT (STDMETHODCALLTYPE *GetAt)(void *This, UINT32 index, void **item);
        HRESULT (STDMETHODCALLTYPE *get_Size)(void *This, UINT32 *size);
    } *lpVtbl;
} WgIVectorView;

typedef struct WgIRadioStatics {
    struct {
        IINSPECTABLE_SLOTS;
        HRESULT (STDMETHODCALLTYPE *GetRadiosAsync)(void *This, WgIAsyncOp **ppOp);
        HRESULT (STDMETHODCALLTYPE *GetDeviceSelector)(void *This, WG_HSTRING *selector);
        HRESULT (STDMETHODCALLTYPE *FromIdAsync)(void *This, WG_HSTRING id, WgIAsyncOp **ppOp);
        HRESULT (STDMETHODCALLTYPE *RequestAccessAsync)(void *This, WgIAsyncOp **ppOp);
    } *lpVtbl;
} WgIRadioStatics;

typedef struct WgIRadio {
    struct {
        IINSPECTABLE_SLOTS;
        HRESULT (STDMETHODCALLTYPE *SetStateAsync)(void *This, INT32 value, WgIAsyncOp **ppOp);
        HRESULT (STDMETHODCALLTYPE *add_StateChanged)(void *This, void *handler, INT64 *token);
        HRESULT (STDMETHODCALLTYPE *remove_StateChanged)(void *This, INT64 token);
        HRESULT (STDMETHODCALLTYPE *get_State)(void *This, INT32 *value);
        HRESULT (STDMETHODCALLTYPE *get_Name)(void *This, WG_HSTRING *value);
        HRESULT (STDMETHODCALLTYPE *get_Kind)(void *This, INT32 *value);
    } *lpVtbl;
} WgIRadio;

/* --------------------------------------------------------------------------
 * Module state
 * -------------------------------------------------------------------------- */
static CRITICAL_SECTION g_cs;
static BOOL g_csInit = FALSE;

static HMODULE g_hWlanDll = NULL;
static BOOL g_wlanLoadAttempted = FALSE;
static PFN_WlanOpenHandle pWlanOpenHandle = NULL;
static PFN_WlanCloseHandle pWlanCloseHandle = NULL;
static PFN_WlanEnumInterfaces pWlanEnumInterfaces = NULL;
static PFN_WlanQueryInterface pWlanQueryInterface = NULL;
static PFN_WlanSetInterface pWlanSetInterface = NULL;
static PFN_WlanGetProfileList pWlanGetProfileList = NULL;
static PFN_WlanScan pWlanScan = NULL;
static PFN_WlanGetAvailableNetworkList pWlanGetAvailableNetworkList = NULL;
static PFN_WlanRegisterNotification pWlanRegisterNotification = NULL;
static PFN_WlanFreeMemory pWlanFreeMemory = NULL;
static HANDLE g_hWlan = NULL;
static BOOL g_wlanNotifRegistered = FALSE;
static volatile HWND g_hScanNotifyWnd = NULL;
static volatile UINT g_uScanNotifyMsg = 0;

static HMODULE g_hCombase = NULL;
static BOOL g_combaseAttempted = FALSE;
static PFN_RoInitialize pRoInitialize = NULL;
static PFN_RoGetActivationFactory pRoGetActivationFactory = NULL;
static PFN_WindowsCreateString pWindowsCreateString = NULL;
static PFN_WindowsDeleteString pWindowsDeleteString = NULL;

static HMODULE g_hIphlp = NULL;
static PFN_NotifyIpInterfaceChange pNotifyIpInterfaceChange = NULL;
static PFN_CancelMibChangeNotify2 pCancelMibChangeNotify2 = NULL;
static HANDLE g_hIpNotify = NULL;
static HANDLE g_hWakeEvent = NULL;

static BOOL g_mockEnabled = FALSE;
static WCHAR g_mockSsid[128] = {0};
static ULONGLONG g_mockRadioOffUntil = 0;

/* --------------------------------------------------------------------------
 * Utilities
 * -------------------------------------------------------------------------- */
const WCHAR *PathBaseNameW(const WCHAR *path) {
    if (!path) return L"";
    const WCHAR *s1 = wcsrchr(path, L'\\');
    const WCHAR *s2 = wcsrchr(path, L'/');
    const WCHAR *s = (s1 > s2) ? s1 : s2;
    return s ? (s + 1) : path;
}

void TrimInPlaceW(WCHAR *s) {
    if (!s || !*s) return;
    size_t len = wcslen(s);
    size_t start = 0;
    while (start < len && iswspace(s[start])) start++;
    size_t end = len;
    while (end > start && iswspace(s[end - 1])) end--;
    if (start > 0) wmemmove(s, s + start, end - start);
    s[end - start] = L'\0';
}

static void NameListAddUnique(NameList *list, const WCHAR *name) {
    if (!list || !name || !name[0]) return;
    if (list->count >= WG_MAX_RULES) return;
    for (int i = 0; i < list->count; i++) {
        if (_wcsicmp(list->items[i], name) == 0) return;
    }
    wcsncpy(list->items[list->count], name, WG_MAX_NAME - 1);
    list->items[list->count][WG_MAX_NAME - 1] = L'\0';
    list->count++;
}

static int CmpNameEntry(const void *a, const void *b) {
    return _wcsicmp((const WCHAR *)a, (const WCHAR *)b);
}

static void DecodeSsid(const WG_DOT11_SSID *ssid, WCHAR *out, size_t cchOut) {
    out[0] = L'\0';
    if (!ssid || ssid->uSSIDLength == 0 || cchOut < 2) return;
    int srcLen = (int)ssid->uSSIDLength;
    if (srcLen > WG_DOT11_SSID_MAX_LENGTH) srcLen = WG_DOT11_SSID_MAX_LENGTH;
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS,
                                (LPCCH)ssid->ucSSID, srcLen, out, (int)(cchOut - 1));
    if (n <= 0) {
        n = MultiByteToWideChar(CP_ACP, 0,
                                (LPCCH)ssid->ucSSID, srcLen, out, (int)(cchOut - 1));
    }
    if (n > 0) out[n] = L'\0';
    else out[0] = L'\0';
}

/* --------------------------------------------------------------------------
 * Dynamic DLL loaders
 * -------------------------------------------------------------------------- */
static void EnsureWlanLoaded(void) {
    if (g_wlanLoadAttempted) return;
    g_wlanLoadAttempted = TRUE;
    g_hWlanDll = LoadLibraryW(L"wlanapi.dll");
    if (!g_hWlanDll) return;
    pWlanOpenHandle = (PFN_WlanOpenHandle)(void *)GetProcAddress(g_hWlanDll, "WlanOpenHandle");
    pWlanCloseHandle = (PFN_WlanCloseHandle)(void *)GetProcAddress(g_hWlanDll, "WlanCloseHandle");
    pWlanEnumInterfaces = (PFN_WlanEnumInterfaces)(void *)GetProcAddress(g_hWlanDll, "WlanEnumInterfaces");
    pWlanQueryInterface = (PFN_WlanQueryInterface)(void *)GetProcAddress(g_hWlanDll, "WlanQueryInterface");
    pWlanSetInterface = (PFN_WlanSetInterface)(void *)GetProcAddress(g_hWlanDll, "WlanSetInterface");
    pWlanGetProfileList = (PFN_WlanGetProfileList)(void *)GetProcAddress(g_hWlanDll, "WlanGetProfileList");
    pWlanScan = (PFN_WlanScan)(void *)GetProcAddress(g_hWlanDll, "WlanScan");
    pWlanGetAvailableNetworkList = (PFN_WlanGetAvailableNetworkList)(void *)GetProcAddress(g_hWlanDll, "WlanGetAvailableNetworkList");
    pWlanRegisterNotification = (PFN_WlanRegisterNotification)(void *)GetProcAddress(g_hWlanDll, "WlanRegisterNotification");
    pWlanFreeMemory = (PFN_WlanFreeMemory)(void *)GetProcAddress(g_hWlanDll, "WlanFreeMemory");
    if (!pWlanOpenHandle || !pWlanCloseHandle || !pWlanEnumInterfaces ||
        !pWlanQueryInterface || !pWlanFreeMemory) {
        FreeLibrary(g_hWlanDll);
        g_hWlanDll = NULL;
        pWlanOpenHandle = NULL;
    }
}

static void EnsureCombaseLoaded(void) {
    if (g_combaseAttempted) return;
    g_combaseAttempted = TRUE;
    g_hCombase = LoadLibraryW(L"combase.dll");
    if (!g_hCombase) return;
    pRoInitialize = (PFN_RoInitialize)(void *)GetProcAddress(g_hCombase, "RoInitialize");
    pRoGetActivationFactory = (PFN_RoGetActivationFactory)(void *)GetProcAddress(g_hCombase, "RoGetActivationFactory");
    pWindowsCreateString = (PFN_WindowsCreateString)(void *)GetProcAddress(g_hCombase, "WindowsCreateString");
    pWindowsDeleteString = (PFN_WindowsDeleteString)(void *)GetProcAddress(g_hCombase, "WindowsDeleteString");
}

static VOID WINAPI WlanNotifyCb(WG_WLAN_NOTIFICATION_DATA *pData, PVOID pContext) {
    (void)pContext;
    HANDLE hEv = g_hWakeEvent;
    if (hEv) SetEvent(hEv);
    if (pData && pData->NotificationSource == WG_WLAN_NOTIFICATION_SOURCE_ACM) {
        DWORD code = pData->NotificationCode;
        if (code == WG_WLAN_ACM_SCAN_COMPLETE ||
            code == WG_WLAN_ACM_SCAN_FAIL ||
            code == WG_WLAN_ACM_SCAN_LIST_REFRESH) {
            HWND hTarget = g_hScanNotifyWnd;
            UINT uMsg = g_uScanNotifyMsg;
            if (hTarget && uMsg && IsWindow(hTarget)) {
                PostMessageW(hTarget, uMsg, (WPARAM)code, 0);
            }
        }
    }
}

static VOID NETIOAPI_API_ IpInterfaceChangeCb(
    PVOID CallerContext, PMIB_IPINTERFACE_ROW Row, MIB_NOTIFICATION_TYPE NotificationType) {
    (void)Row;
    (void)NotificationType;
    HANDLE hEv = (HANDLE)CallerContext;
    if (hEv) SetEvent(hEv);
}

static HANDLE EnsureWlanHandleLocked(DWORD *outErr) {
    if (outErr) *outErr = ERROR_SUCCESS;
    EnsureWlanLoaded();
    if (!pWlanOpenHandle) {
        if (outErr) *outErr = ERROR_MOD_NOT_FOUND;
        return NULL;
    }
    if (!g_hWlan) {
        DWORD neg = 0;
        DWORD err = pWlanOpenHandle(2, NULL, &neg, &g_hWlan);
        if (err != ERROR_SUCCESS) {
            g_hWlan = NULL;
            g_wlanNotifRegistered = FALSE;
            if (outErr) *outErr = err;
            return NULL;
        }
    }
    if (g_hWlan && !g_wlanNotifRegistered && pWlanRegisterNotification) {
        DWORD prev = 0;
        if (pWlanRegisterNotification(g_hWlan, WG_WLAN_NOTIFICATION_SOURCE_ACM, TRUE,
                                      WlanNotifyCb, NULL, NULL, &prev) == ERROR_SUCCESS) {
            g_wlanNotifRegistered = TRUE;
        }
    }
    return g_hWlan;
}

static void CloseWlanHandleLocked(void) {
    if (g_hWlan && pWlanCloseHandle) {
        if (g_wlanNotifRegistered && pWlanRegisterNotification) {
            pWlanRegisterNotification(g_hWlan, 0, TRUE, NULL, NULL, NULL, NULL);
        }
        pWlanCloseHandle(g_hWlan, NULL);
    }
    g_hWlan = NULL;
    g_wlanNotifRegistered = FALSE;
}

static BOOL IsWlanHandleError(DWORD err) {
    return err == ERROR_INVALID_HANDLE || err == RPC_S_SERVER_UNAVAILABLE ||
           err == ERROR_SERVICE_NOT_ACTIVE || err == ERROR_SHUTDOWN_IN_PROGRESS;
}

/* --------------------------------------------------------------------------
 * Init / Shutdown / Mock / Event Watch
 * -------------------------------------------------------------------------- */
void WifiCoreInit(void) {
    if (!g_csInit) {
        InitializeCriticalSection(&g_cs);
        g_csInit = TRUE;
    }
}

void WifiCoreShutdown(void) {
    WifiStopEventWatch();
    if (g_csInit) {
        EnterCriticalSection(&g_cs);
        CloseWlanHandleLocked();
        LeaveCriticalSection(&g_cs);
        DeleteCriticalSection(&g_cs);
        g_csInit = FALSE;
    }
    if (g_hWlanDll) {
        FreeLibrary(g_hWlanDll);
        g_hWlanDll = NULL;
    }
    if (g_hCombase) {
        FreeLibrary(g_hCombase);
        g_hCombase = NULL;
    }
    if (g_hIphlp) {
        FreeLibrary(g_hIphlp);
        g_hIphlp = NULL;
    }
}

void WifiSetMockSsid(const WCHAR *ssid) {
    if (!ssid || !ssid[0]) {
        g_mockEnabled = FALSE;
        g_mockSsid[0] = L'\0';
        g_mockRadioOffUntil = 0;
        return;
    }
    g_mockEnabled = TRUE;
    wcsncpy(g_mockSsid, ssid, _countof(g_mockSsid) - 1);
    g_mockSsid[_countof(g_mockSsid) - 1] = L'\0';
    g_mockRadioOffUntil = 0;
}

BOOL WifiIsMockMode(void) {
    return g_mockEnabled;
}

void WifiStartEventWatch(HANDLE hWakeEvent) {
    if (!g_csInit) WifiCoreInit();
    EnterCriticalSection(&g_cs);
    g_hWakeEvent = hWakeEvent;
    if (!g_hIphlp) {
        g_hIphlp = LoadLibraryW(L"iphlpapi.dll");
        if (g_hIphlp) {
            pNotifyIpInterfaceChange = (PFN_NotifyIpInterfaceChange)(void *)
                GetProcAddress(g_hIphlp, "NotifyIpInterfaceChange");
            pCancelMibChangeNotify2 = (PFN_CancelMibChangeNotify2)(void *)
                GetProcAddress(g_hIphlp, "CancelMibChangeNotify2");
        }
    }
    if (pNotifyIpInterfaceChange && !g_hIpNotify) {
        pNotifyIpInterfaceChange(AF_UNSPEC, IpInterfaceChangeCb, hWakeEvent,
                                 FALSE, &g_hIpNotify);
    }
    DWORD dummy = 0;
    EnsureWlanHandleLocked(&dummy);
    LeaveCriticalSection(&g_cs);
}

void WifiStopEventWatch(void) {
    if (!g_csInit) return;
    EnterCriticalSection(&g_cs);
    if (g_hIpNotify && pCancelMibChangeNotify2) {
        pCancelMibChangeNotify2(g_hIpNotify);
        g_hIpNotify = NULL;
    }
    if (g_hWlan && g_wlanNotifRegistered && pWlanRegisterNotification) {
        pWlanRegisterNotification(g_hWlan, 0, TRUE, NULL, NULL, NULL, NULL);
        g_wlanNotifRegistered = FALSE;
    }
    g_hWakeEvent = NULL;
    LeaveCriticalSection(&g_cs);
}

/* --------------------------------------------------------------------------
 * Adapters helper (IF_TYPE_IEEE80211 GUID collection)
 * -------------------------------------------------------------------------- */
static int CollectWifiAdapterGuids(GUID *outGuids, int maxGuids, BOOL *outAnyUp, BOOL *outAnyPresent) {
    if (outAnyUp) *outAnyUp = FALSE;
    if (outAnyPresent) *outAnyPresent = FALSE;
    int count = 0;
    ULONG bufLen = 16384;
    PIP_ADAPTER_ADDRESSES addrs = (PIP_ADAPTER_ADDRESSES)malloc(bufLen);
    if (!addrs) return 0;

    ULONG ret = GetAdaptersAddresses(
        AF_UNSPEC,
        GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER,
        NULL, addrs, &bufLen);
    if (ret == ERROR_BUFFER_OVERFLOW) {
        free(addrs);
        addrs = (PIP_ADAPTER_ADDRESSES)malloc(bufLen);
        if (!addrs) return 0;
        ret = GetAdaptersAddresses(
            AF_UNSPEC,
            GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER,
            NULL, addrs, &bufLen);
    }
    if (ret == NO_ERROR) {
        for (PIP_ADAPTER_ADDRESSES a = addrs; a != NULL; a = a->Next) {
            if (a->IfType == WG_IF_TYPE_IEEE80211) {
                if (outAnyPresent) *outAnyPresent = TRUE;
                if (a->OperStatus == IfOperStatusUp && outAnyUp) *outAnyUp = TRUE;
                if (a->AdapterName && count < maxGuids) {
                    WCHAR guidW[64];
                    if (MultiByteToWideChar(CP_ACP, 0, a->AdapterName, -1, guidW, 64) > 0) {
                        GUID g;
                        if (SUCCEEDED(CLSIDFromString(guidW, &g))) {
                            outGuids[count++] = g;
                        }
                    }
                }
            }
        }
    }
    free(addrs);
    return count;
}

static BOOL NlmQueryByAdapterGuids(const GUID *guids, int guidCount,
                                   WCHAR *outDesc, size_t cchDesc,
                                   WCHAR *outName, size_t cchName) {
    outDesc[0] = L'\0';
    outName[0] = L'\0';
    if (guidCount <= 0) return FALSE;

    BOOL needUninit = FALSE;
    HRESULT hrInit = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    if (SUCCEEDED(hrInit)) needUninit = TRUE;

    BOOL found = FALSE;
    WgINetworkListManager *pNlm = NULL;
    HRESULT hr = CoCreateInstance(&WG_CLSID_NetworkListManager, NULL, CLSCTX_ALL,
                                  &WG_IID_INetworkListManager, (void **)&pNlm);
    if (SUCCEEDED(hr) && pNlm) {
        WgIEnumUnknown *pEnum = NULL;
        hr = pNlm->lpVtbl->GetNetworkConnections(pNlm, &pEnum);
        if (SUCCEEDED(hr) && pEnum) {
            void *rawConn = NULL;
            ULONG fetched = 0;
            while (!found && SUCCEEDED(pEnum->lpVtbl->Next(pEnum, 1, &rawConn, &fetched)) && fetched == 1) {
                WgINetworkConnection *pConn = NULL;
                IUnknown *pUnk = (IUnknown *)rawConn;
                if (SUCCEEDED(pUnk->lpVtbl->QueryInterface(pUnk, &WG_IID_INetworkConnection, (void **)&pConn)) && pConn) {
                    VARIANT_BOOL isConn = VARIANT_FALSE;
                    GUID adapterId = {0};
                    if (SUCCEEDED(pConn->lpVtbl->get_IsConnected(pConn, &isConn)) && isConn &&
                        SUCCEEDED(pConn->lpVtbl->GetAdapterId(pConn, &adapterId))) {
                        for (int i = 0; i < guidCount; i++) {
                            if (IsEqualGUID(&adapterId, &guids[i])) {
                                VgINetwork *pNet = NULL;
                                if (SUCCEEDED(pConn->lpVtbl->GetNetwork(pConn, &pNet)) && pNet) {
                                    BSTR bName = NULL, bDesc = NULL;
                                    pNet->lpVtbl->GetName(pNet, &bName);
                                    pNet->lpVtbl->GetDescription(pNet, &bDesc);
                                    if (bName && bName[0]) {
                                        wcsncpy(outName, bName, cchName - 1);
                                        outName[cchName - 1] = L'\0';
                                    }
                                    if (bDesc && bDesc[0]) {
                                        wcsncpy(outDesc, bDesc, cchDesc - 1);
                                        outDesc[cchDesc - 1] = L'\0';
                                    }
                                    if (bName) SysFreeString(bName);
                                    if (bDesc) SysFreeString(bDesc);
                                    pNet->lpVtbl->Release(pNet);
                                    found = (outDesc[0] != L'\0' || outName[0] != L'\0');
                                }
                                break;
                            }
                        }
                    }
                    pConn->lpVtbl->Release(pConn);
                }
                pUnk->lpVtbl->Release(pUnk);
            }
            pEnum->lpVtbl->Release(pEnum);
        }
        pNlm->lpVtbl->Release(pNlm);
    }
    if (needUninit) CoUninitialize();
    return found;
}

/* --------------------------------------------------------------------------
 * Dual-Layer Wi-Fi Detection
 * -------------------------------------------------------------------------- */
void WifiQueryCurrent(WifiStatus *out) {
    ZeroMemory(out, sizeof(*out));
    if (!g_csInit) WifiCoreInit();

    if (g_mockEnabled) {
        out->hasWifiAdapter = TRUE;
        if (g_mockRadioOffUntil > GetTickCount64()) {
            out->radioOff = TRUE;
            out->connected = FALSE;
        } else {
            out->radioOff = FALSE;
            out->connected = TRUE;
            wcsncpy(out->ssid, g_mockSsid, _countof(out->ssid) - 1);
            wcsncpy(out->altName, g_mockSsid, _countof(out->altName) - 1);
        }
        return;
    }

    /* Layer 1: Dynamic wlanapi.dll */
    EnterCriticalSection(&g_cs);
    DWORD wlanErr = ERROR_SUCCESS;
    HANDLE hWlan = EnsureWlanHandleLocked(&wlanErr);
    if (hWlan) {
        WG_WLAN_INTERFACE_INFO_LIST *pList = NULL;
        DWORD err = pWlanEnumInterfaces(hWlan, NULL, &pList);
        if (IsWlanHandleError(err)) {
            CloseWlanHandleLocked();
            hWlan = EnsureWlanHandleLocked(&wlanErr);
            if (hWlan) err = pWlanEnumInterfaces(hWlan, NULL, &pList);
        }
        if (err == ERROR_ACCESS_DENIED) {
            out->locationDenied = TRUE;
        } else if (err == ERROR_SUCCESS && pList) {
            if (pList->dwNumberOfItems > 0) {
                out->hasWifiAdapter = TRUE;
                BOOL anyRadioOn = FALSE;
                BOOL sawRadioState = FALSE;
                for (DWORD i = 0; i < pList->dwNumberOfItems; i++) {
                    WG_WLAN_INTERFACE_INFO *info = &pList->InterfaceInfo[i];
                    DWORD dataSize = 0;
                    PVOID pData = NULL;
                    DWORD rErr = pWlanQueryInterface(hWlan, &info->InterfaceGuid,
                                                     WG_WLAN_INTF_OPCODE_RADIO_STATE,
                                                     NULL, &dataSize, &pData, NULL);
                    if (rErr == ERROR_ACCESS_DENIED) {
                        out->locationDenied = TRUE;
                    } else if (rErr == ERROR_SUCCESS && pData &&
                               dataSize >= sizeof(DWORD) + sizeof(WG_WLAN_PHY_RADIO_STATE)) {
                        WG_WLAN_RADIO_STATE *rs = (WG_WLAN_RADIO_STATE *)pData;
                        for (DWORD p = 0; p < rs->dwNumberOfPhys && p < WG_WLAN_MAX_PHY_INDEX; p++) {
                            sawRadioState = TRUE;
                            if (rs->PhyRadioState[p].dot11SoftwareRadioState == WG_DOT11_RADIO_STATE_ON &&
                                rs->PhyRadioState[p].dot11HardwareRadioState == WG_DOT11_RADIO_STATE_ON) {
                                anyRadioOn = TRUE;
                            }
                        }
                    }
                    if (pData) pWlanFreeMemory(pData);

                    if (!out->connected && info->isState == WG_WLAN_INTERFACE_STATE_CONNECTED) {
                        dataSize = 0;
                        pData = NULL;
                        DWORD cErr = pWlanQueryInterface(hWlan, &info->InterfaceGuid,
                                                         WG_WLAN_INTF_OPCODE_CURRENT_CONNECTION,
                                                         NULL, &dataSize, &pData, NULL);
                        if (cErr == ERROR_ACCESS_DENIED) {
                            out->locationDenied = TRUE;
                        } else if (cErr == ERROR_SUCCESS && pData &&
                                   dataSize >= sizeof(WG_WLAN_CONNECTION_ATTRIBUTES)) {
                            WG_WLAN_CONNECTION_ATTRIBUTES *ca = (WG_WLAN_CONNECTION_ATTRIBUTES *)pData;
                            DecodeSsid(&ca->wlanAssociationAttributes.dot11Ssid,
                                       out->ssid, _countof(out->ssid));
                            wcsncpy(out->altName, ca->strProfileName, _countof(out->altName) - 1);
                            out->altName[_countof(out->altName) - 1] = L'\0';
                            if (out->ssid[0] == L'\0' && out->altName[0] != L'\0') {
                                wcsncpy(out->ssid, out->altName, _countof(out->ssid) - 1);
                            }
                            if (out->ssid[0] != L'\0') {
                                out->connected = TRUE;
                                out->radioOff = FALSE;
                            }
                        }
                        if (pData) pWlanFreeMemory(pData);
                    }
                }
                if (sawRadioState && !anyRadioOn && !out->connected) {
                    out->radioOff = TRUE;
                }
            }
            pWlanFreeMemory(pList);
        }
    }
    LeaveCriticalSection(&g_cs);

    /* Layer 2: GetAdaptersAddresses + COM INetworkListManager fallback
     * Works even when Windows 11 24H2 Location Services is Deny! */
    GUID wifiGuids[16];
    BOOL anyUp = FALSE, anyPresent = FALSE;
    int guidCount = CollectWifiAdapterGuids(wifiGuids, 16, &anyUp, &anyPresent);
    if (anyPresent) out->hasWifiAdapter = TRUE;

    if (!out->connected && anyUp && guidCount > 0) {
        WCHAR desc[128], name[128];
        if (NlmQueryByAdapterGuids(wifiGuids, guidCount, desc, 128, name, 128)) {
            if (desc[0]) {
                wcsncpy(out->ssid, desc, _countof(out->ssid) - 1);
            } else {
                wcsncpy(out->ssid, name, _countof(out->ssid) - 1);
            }
            wcsncpy(out->altName, name, _countof(out->altName) - 1);
            out->connected = TRUE;
            out->radioOff = FALSE;
        }
    }
}

/* Strip trailing " <digits>" (e.g. Windows duplicate profile "OfficeWiFi 2" -> "OfficeWiFi") */
static BOOL StripDupSuffix(const WCHAR *src, WCHAR *out, size_t cchOut) {
    if (!src || !src[0]) return FALSE;
    size_t len = wcslen(src);
    size_t i = len;
    while (i > 0 && iswdigit(src[i - 1])) i--;
    if (i < len && i > 1 && src[i - 1] == L' ') {
        size_t baseLen = i - 1;
        if (baseLen >= cchOut) baseLen = cchOut - 1;
        wmemcpy(out, src, baseLen);
        out[baseLen] = L'\0';
        return TRUE;
    }
    return FALSE;
}

BOOL WifiMatchesRule(const WifiStatus *st, const WCHAR *ruleSsid) {
    if (!st || !st->connected || !ruleSsid || !ruleSsid[0]) return FALSE;
    if (st->ssid[0] && _wcsicmp(st->ssid, ruleSsid) == 0) return TRUE;
    if (st->altName[0] && _wcsicmp(st->altName, ruleSsid) == 0) return TRUE;
    if (st->locationDenied && st->altName[0]) {
        WCHAR base[128];
        if (StripDupSuffix(st->altName, base, _countof(base)) &&
            _wcsicmp(base, ruleSsid) == 0) {
            return TRUE;
        }
    }
    return FALSE;
}

void WifiSetScanNotifyWindow(HWND hWnd, UINT msg) {
    g_hScanNotifyWnd = hWnd;
    g_uScanNotifyMsg = msg;
}

BOOL WifiTriggerScan(void) {
    if (g_mockEnabled) {
        HWND hTarget = g_hScanNotifyWnd;
        UINT uMsg = g_uScanNotifyMsg;
        if (hTarget && uMsg && IsWindow(hTarget)) {
            PostMessageW(hTarget, uMsg, WG_WLAN_ACM_SCAN_COMPLETE, 0);
        }
        return TRUE;
    }
    if (!g_csInit) WifiCoreInit();
    EnterCriticalSection(&g_cs);
    DWORD wlanErr = ERROR_SUCCESS;
    HANDLE hWlan = EnsureWlanHandleLocked(&wlanErr);
    if (!hWlan || !pWlanScan) {
        LeaveCriticalSection(&g_cs);
        return FALSE;
    }
    int okCount = 0;
    WG_WLAN_INTERFACE_INFO_LIST *pList = NULL;
    DWORD err = pWlanEnumInterfaces(hWlan, NULL, &pList);
    if (IsWlanHandleError(err)) {
        CloseWlanHandleLocked();
        hWlan = EnsureWlanHandleLocked(&wlanErr);
        if (hWlan) err = pWlanEnumInterfaces(hWlan, NULL, &pList);
    }
    if (err == ERROR_SUCCESS && pList) {
        for (DWORD i = 0; i < pList->dwNumberOfItems; i++) {
            if (pWlanScan(hWlan, &pList->InterfaceInfo[i].InterfaceGuid,
                          NULL, NULL, NULL) == ERROR_SUCCESS) {
                okCount++;
            }
        }
        pWlanFreeMemory(pList);
    }
    LeaveCriticalSection(&g_cs);
    return okCount > 0;
}

static void UpsertScanItem(WifiScanList *out, const WCHAR *ssid, ULONG sig,
                           BOOL conn, BOOL saved, BOOL inRange, BOOL secured) {
    if (!out || !ssid || !ssid[0]) return;
    for (int k = 0; k < out->count; k++) {
        if (_wcsicmp(out->items[k].ssid, ssid) == 0) {
            if (!out->items[k].isInRange && inRange) out->inRangeCount++;
            if (sig > out->items[k].signalQuality) out->items[k].signalQuality = sig;
            out->items[k].isConnected |= conn;
            out->items[k].isSaved |= saved;
            out->items[k].isInRange |= inRange;
            out->items[k].isSecured |= secured;
            return;
        }
    }
    if (out->count >= WG_MAX_RULES) return;
    WifiScanItem *it = &out->items[out->count++];
    wcsncpy(it->ssid, ssid, _countof(it->ssid) - 1);
    it->ssid[_countof(it->ssid) - 1] = L'\0';
    it->signalQuality = sig;
    it->isConnected = conn;
    it->isSaved = saved;
    it->isInRange = inRange;
    it->isSecured = secured;
    if (inRange) out->inRangeCount++;
}

static int CmpWifiScanItem(const void *a, const void *b) {
    const WifiScanItem *x = (const WifiScanItem *)a;
    const WifiScanItem *y = (const WifiScanItem *)b;
    if (x->isConnected != y->isConnected) return y->isConnected - x->isConnected;
    if (x->isInRange != y->isInRange) return y->isInRange - x->isInRange;
    if (x->signalQuality != y->signalQuality) return (y->signalQuality > x->signalQuality) ? 1 : -1;
    return _wcsicmp(x->ssid, y->ssid);
}

void WifiGetScannedNetworks(BOOL includeOfflineSaved, WifiScanList *out) {
    ZeroMemory(out, sizeof(*out));
    if (!g_csInit) WifiCoreInit();

    if (g_mockEnabled) {
        out->wlanServiceActive = TRUE;
        out->hasWifiAdapter = TRUE;
        out->radioOff = (g_mockRadioOffUntil > GetTickCount64());
        if (!out->radioOff) {
            UpsertScanItem(out, g_mockSsid, 92, TRUE, TRUE, TRUE, TRUE);
            UpsertScanItem(out, L"ChinaNet-Office-5G", 78, FALSE, FALSE, TRUE, TRUE);
            UpsertScanItem(out, L"Guest_Free_WiFi", 54, FALSE, FALSE, TRUE, FALSE);
        }
        if (out->count > 1) {
            qsort(out->items, (size_t)out->count, sizeof(out->items[0]), CmpWifiScanItem);
        }
        return;
    }

    EnterCriticalSection(&g_cs);
    DWORD wlanErr = ERROR_SUCCESS;
    HANDLE hWlan = EnsureWlanHandleLocked(&wlanErr);
    if (hWlan) {
        out->wlanServiceActive = TRUE;
        WG_WLAN_INTERFACE_INFO_LIST *pIfList = NULL;
        DWORD err = pWlanEnumInterfaces(hWlan, NULL, &pIfList);
        if (IsWlanHandleError(err)) {
            CloseWlanHandleLocked();
            hWlan = EnsureWlanHandleLocked(&wlanErr);
            if (hWlan) err = pWlanEnumInterfaces(hWlan, NULL, &pIfList);
        }
        if (err == ERROR_ACCESS_DENIED) {
            out->locationDenied = TRUE;
        } else if (err == ERROR_SUCCESS && pIfList) {
            if (pIfList->dwNumberOfItems > 0) {
                out->hasWifiAdapter = TRUE;
                BOOL anyRadioOn = FALSE;
                BOOL sawRadioState = FALSE;
                for (DWORD i = 0; i < pIfList->dwNumberOfItems; i++) {
                    WG_WLAN_INTERFACE_INFO *info = &pIfList->InterfaceInfo[i];
                    DWORD dataSize = 0;
                    PVOID pData = NULL;
                    DWORD rErr = pWlanQueryInterface(hWlan, &info->InterfaceGuid,
                                                     WG_WLAN_INTF_OPCODE_RADIO_STATE,
                                                     NULL, &dataSize, &pData, NULL);
                    if (rErr == ERROR_ACCESS_DENIED) {
                        out->locationDenied = TRUE;
                    } else if (rErr == ERROR_SUCCESS && pData &&
                               dataSize >= sizeof(DWORD) + sizeof(WG_WLAN_PHY_RADIO_STATE)) {
                        WG_WLAN_RADIO_STATE *rs = (WG_WLAN_RADIO_STATE *)pData;
                        for (DWORD p = 0; p < rs->dwNumberOfPhys && p < WG_WLAN_MAX_PHY_INDEX; p++) {
                            sawRadioState = TRUE;
                            if (rs->PhyRadioState[p].dot11SoftwareRadioState == WG_DOT11_RADIO_STATE_ON &&
                                rs->PhyRadioState[p].dot11HardwareRadioState == WG_DOT11_RADIO_STATE_ON) {
                                anyRadioOn = TRUE;
                            }
                        }
                    }
                    if (pData) pWlanFreeMemory(pData);

                    if (pWlanGetAvailableNetworkList) {
                        WG_WLAN_AVAILABLE_NETWORK_LIST *pAvail = NULL;
                        DWORD aErr = pWlanGetAvailableNetworkList(
                            hWlan, &info->InterfaceGuid, 0, NULL, &pAvail);
                        if (aErr == ERROR_ACCESS_DENIED) {
                            out->locationDenied = TRUE;
                        } else if (aErr == ERROR_SUCCESS && pAvail) {
                            for (DWORD j = 0; j < pAvail->dwNumberOfItems; j++) {
                                WG_WLAN_AVAILABLE_NETWORK *net = &pAvail->Network[j];
                                WCHAR ssid[128];
                                DecodeSsid(&net->dot11Ssid, ssid, _countof(ssid));
                                if (!ssid[0] && net->strProfileName[0]) {
                                    wcsncpy(ssid, net->strProfileName, _countof(ssid) - 1);
                                    ssid[_countof(ssid) - 1] = L'\0';
                                }
                                if (!ssid[0]) continue;
                                BOOL conn = (net->dwFlags & WG_WLAN_AVAILABLE_NETWORK_CONNECTED) != 0;
                                BOOL saved = (net->dwFlags & WG_WLAN_AVAILABLE_NETWORK_HAS_PROFILE) != 0 ||
                                             net->strProfileName[0] != L'\0';
                                BOOL inRange = (net->uNumberOfBssids > 0) || conn ||
                                               (net->wlanSignalQuality > 0);
                                if (!inRange && !includeOfflineSaved) continue;
                                UpsertScanItem(out, ssid, net->wlanSignalQuality,
                                               conn, saved, inRange, net->bSecurityEnabled);
                            }
                            pWlanFreeMemory(pAvail);
                        }
                    }

                    if (includeOfflineSaved && pWlanGetProfileList) {
                        WG_WLAN_PROFILE_INFO_LIST *pProfs = NULL;
                        if (pWlanGetProfileList(hWlan, &info->InterfaceGuid,
                                                NULL, &pProfs) == ERROR_SUCCESS && pProfs) {
                            for (DWORD j = 0; j < pProfs->dwNumberOfItems; j++) {
                                UpsertScanItem(out, pProfs->ProfileInfo[j].strProfileName,
                                               0, FALSE, TRUE, FALSE, TRUE);
                            }
                            pWlanFreeMemory(pProfs);
                        }
                    }
                }
                if (sawRadioState && !anyRadioOn && out->inRangeCount == 0) {
                    out->radioOff = TRUE;
                }
            }
            pWlanFreeMemory(pIfList);
        }
    }
    LeaveCriticalSection(&g_cs);

    GUID guids[16];
    BOOL anyUp = FALSE, anyPresent = FALSE;
    CollectWifiAdapterGuids(guids, 16, &anyUp, &anyPresent);
    if (anyPresent) out->hasWifiAdapter = TRUE;

    if (out->locationDenied || !out->wlanServiceActive) {
        WifiStatus cur;
        WifiQueryCurrent(&cur);
        if (cur.connected && cur.ssid[0]) {
            UpsertScanItem(out, cur.ssid, 100, TRUE, TRUE, TRUE, TRUE);
        }
    }

    if (out->count > 1) {
        qsort(out->items, (size_t)out->count, sizeof(out->items[0]), CmpWifiScanItem);
    }
}

void WifiListKnownNames(NameList *out) {
    ZeroMemory(out, sizeof(*out));
    WifiStatus cur;
    WifiQueryCurrent(&cur);
    if (cur.connected) {
        if (cur.ssid[0]) NameListAddUnique(out, cur.ssid);
        if (cur.altName[0]) NameListAddUnique(out, cur.altName);
    }

    /* Saved profiles from wlanapi if available */
    EnterCriticalSection(&g_cs);
    DWORD wlanErr = ERROR_SUCCESS;
    HANDLE hWlan = EnsureWlanHandleLocked(&wlanErr);
    if (hWlan && pWlanGetProfileList) {
        WG_WLAN_INTERFACE_INFO_LIST *pList = NULL;
        if (pWlanEnumInterfaces(hWlan, NULL, &pList) == ERROR_SUCCESS && pList) {
            for (DWORD i = 0; i < pList->dwNumberOfItems; i++) {
                WG_WLAN_PROFILE_INFO_LIST *pProfs = NULL;
                if (pWlanGetProfileList(hWlan, &pList->InterfaceInfo[i].InterfaceGuid,
                                        NULL, &pProfs) == ERROR_SUCCESS && pProfs) {
                    for (DWORD j = 0; j < pProfs->dwNumberOfItems; j++) {
                        NameListAddUnique(out, pProfs->ProfileInfo[j].strProfileName);
                    }
                    pWlanFreeMemory(pProfs);
                }
            }
            pWlanFreeMemory(pList);
        }
    }
    LeaveCriticalSection(&g_cs);

    /* Fallback historical networks from INetworkListManager */
    BOOL needUninit = FALSE;
    if (SUCCEEDED(CoInitializeEx(NULL, COINIT_MULTITHREADED))) needUninit = TRUE;
    WgINetworkListManager *pNlm = NULL;
    if (SUCCEEDED(CoCreateInstance(&WG_CLSID_NetworkListManager, NULL, CLSCTX_ALL,
                                   &WG_IID_INetworkListManager, (void **)&pNlm)) && pNlm) {
        WgIEnumUnknown *pEnum = NULL;
        /* NLM_ENUM_NETWORK_ALL = 3 */
        if (SUCCEEDED(pNlm->lpVtbl->GetNetworks(pNlm, 3, &pEnum)) && pEnum) {
            void *rawNet = NULL;
            ULONG fetched = 0;
            while (SUCCEEDED(pEnum->lpVtbl->Next(pEnum, 1, &rawNet, &fetched)) && fetched == 1) {
                VgINetwork *pNet = NULL;
                IUnknown *pUnk = (IUnknown *)rawNet;
                if (SUCCEEDED(pUnk->lpVtbl->QueryInterface(pUnk, &WG_IID_INetwork, (void **)&pNet)) && pNet) {
                    BSTR bName = NULL, bDesc = NULL;
                    pNet->lpVtbl->GetName(pNet, &bName);
                    pNet->lpVtbl->GetDescription(pNet, &bDesc);
                    if (bDesc && bDesc[0]) NameListAddUnique(out, bDesc);
                    if (bName && bName[0]) NameListAddUnique(out, bName);
                    if (bName) SysFreeString(bName);
                    if (bDesc) SysFreeString(bDesc);
                    pNet->lpVtbl->Release(pNet);
                }
                pUnk->lpVtbl->Release(pUnk);
            }
            pEnum->lpVtbl->Release(pEnum);
        }
        pNlm->lpVtbl->Release(pNlm);
    }
    if (needUninit) CoUninitialize();
}

/* --------------------------------------------------------------------------
 * WinRT Async await helper & Dual-Engine Wi-Fi Switch Shutoff
 * -------------------------------------------------------------------------- */
static BOOL AwaitWinRtOp(WgIAsyncOp *pOp, DWORD timeoutMs) {
    if (!pOp) return FALSE;
    WgIAsyncInfo *pInfo = NULL;
    if (FAILED(pOp->lpVtbl->QueryInterface(pOp, &WG_IID_IAsyncInfo, (void **)&pInfo)) || !pInfo) {
        return FALSE;
    }
    ULONGLONG start = GetTickCount64();
    INT32 status = 0; /* Started = 0, Completed = 1, Canceled = 2, Error = 3 */
    while (SUCCEEDED(pInfo->lpVtbl->get_Status(pInfo, &status)) && status == 0) {
        if (GetTickCount64() - start >= timeoutMs) {
            pInfo->lpVtbl->Cancel(pInfo);
            break;
        }
        Sleep(5);
    }
    pInfo->lpVtbl->Release(pInfo);
    return status == 1;
}

static void CloseWinRtOp(WgIAsyncOp *pOp) {
    if (!pOp) return;
    WgIAsyncInfo *pInfo = NULL;
    if (SUCCEEDED(pOp->lpVtbl->QueryInterface(pOp, &WG_IID_IAsyncInfo, (void **)&pInfo)) && pInfo) {
        pInfo->lpVtbl->Close(pInfo);
        pInfo->lpVtbl->Release(pInfo);
    }
}

static int TurnOffRadiosWinRT(INT32 *outAccessStatus, int *outWifiRadioCount) {
    if (outAccessStatus) *outAccessStatus = -1;
    if (outWifiRadioCount) *outWifiRadioCount = 0;

    EnsureCombaseLoaded();
    if (!pRoInitialize || !pRoGetActivationFactory ||
        !pWindowsCreateString || !pWindowsDeleteString) {
        return 0;
    }

    pRoInitialize(1 /* RO_INIT_MULTITHREADED */);

    const WCHAR *className = L"Windows.Devices.Radios.Radio";
    WG_HSTRING hClass = NULL;
    if (FAILED(pWindowsCreateString(className, (UINT32)wcslen(className), &hClass)) || !hClass) {
        return 0;
    }

    int turnedOff = 0;
    WgIRadioStatics *pStatics = NULL;
    HRESULT hr = pRoGetActivationFactory(hClass, &WG_IID_IRadioStatics, (void **)&pStatics);
    pWindowsDeleteString(hClass);
    if (FAILED(hr) || !pStatics) return 0;

    WgIAsyncOp *pAccOp = NULL;
    if (SUCCEEDED(pStatics->lpVtbl->RequestAccessAsync(pStatics, &pAccOp)) && pAccOp) {
        if (AwaitWinRtOp(pAccOp, 2000)) {
            INT32 access = 0;
            if (SUCCEEDED(pAccOp->lpVtbl->GetResults(pAccOp, &access))) {
                if (outAccessStatus) *outAccessStatus = access;
            }
        }
        CloseWinRtOp(pAccOp);
        pAccOp->lpVtbl->Release(pAccOp);
    }

    WgIAsyncOp *pListOp = NULL;
    if (SUCCEEDED(pStatics->lpVtbl->GetRadiosAsync(pStatics, &pListOp)) && pListOp) {
        if (AwaitWinRtOp(pListOp, 3000)) {
            WgIVectorView *pVec = NULL;
            if (SUCCEEDED(pListOp->lpVtbl->GetResults(pListOp, &pVec)) && pVec) {
                UINT32 size = 0;
                if (SUCCEEDED(pVec->lpVtbl->get_Size(pVec, &size))) {
                    for (UINT32 i = 0; i < size; i++) {
                        IUnknown *pItem = NULL;
                        if (SUCCEEDED(pVec->lpVtbl->GetAt(pVec, i, (void **)&pItem)) && pItem) {
                            WgIRadio *pRadio = NULL;
                            if (SUCCEEDED(pItem->lpVtbl->QueryInterface(pItem, &WG_IID_IRadio, (void **)&pRadio)) && pRadio) {
                                INT32 kind = 0;
                                if (SUCCEEDED(pRadio->lpVtbl->get_Kind(pRadio, &kind)) && kind == 1 /* RadioKind_WiFi */) {
                                    if (outWifiRadioCount) (*outWifiRadioCount)++;
                                    WgIAsyncOp *pSetOp = NULL;
                                    if (SUCCEEDED(pRadio->lpVtbl->SetStateAsync(pRadio, 2 /* RadioState_Off */, &pSetOp)) && pSetOp) {
                                        if (AwaitWinRtOp(pSetOp, 3000)) {
                                            INT32 setRes = 0;
                                            if (SUCCEEDED(pSetOp->lpVtbl->GetResults(pSetOp, &setRes)) && setRes == 1 /* Allowed */) {
                                                turnedOff++;
                                            }
                                        }
                                        CloseWinRtOp(pSetOp);
                                        pSetOp->lpVtbl->Release(pSetOp);
                                    }
                                }
                                pRadio->lpVtbl->Release(pRadio);
                            }
                            pItem->lpVtbl->Release(pItem);
                        }
                    }
                }
                pVec->lpVtbl->Release(pVec);
            }
        }
        CloseWinRtOp(pListOp);
        pListOp->lpVtbl->Release(pListOp);
    }

    pStatics->lpVtbl->Release(pStatics);
    return turnedOff;
}

static void AddUniqueGuid(GUID *arr, int *count, int maxCount, const GUID *g) {
    for (int i = 0; i < *count; i++) {
        if (IsEqualGUID(&arr[i], g)) return;
    }
    if (*count < maxCount) {
        arr[(*count)++] = *g;
    }
}

static int TurnOffRadiosWlanApi(void) {
    int turnedOff = 0;
    GUID guids[16];
    int guidCount = 0;

    BOOL anyUp = FALSE, anyPresent = FALSE;
    guidCount = CollectWifiAdapterGuids(guids, 16, &anyUp, &anyPresent);

    EnterCriticalSection(&g_cs);
    DWORD wlanErr = ERROR_SUCCESS;
    HANDLE hWlan = EnsureWlanHandleLocked(&wlanErr);
    if (hWlan && pWlanSetInterface) {
        WG_WLAN_INTERFACE_INFO_LIST *pList = NULL;
        if (pWlanEnumInterfaces(hWlan, NULL, &pList) == ERROR_SUCCESS && pList) {
            for (DWORD i = 0; i < pList->dwNumberOfItems; i++) {
                AddUniqueGuid(guids, &guidCount, 16, &pList->InterfaceInfo[i].InterfaceGuid);
            }
            pWlanFreeMemory(pList);
        }

        for (int i = 0; i < guidCount; i++) {
            DWORD phyCount = 1;
            DWORD dataSize = 0;
            PVOID pData = NULL;
            if (pWlanQueryInterface(hWlan, &guids[i], WG_WLAN_INTF_OPCODE_RADIO_STATE,
                                    NULL, &dataSize, &pData, NULL) == ERROR_SUCCESS &&
                pData && dataSize >= sizeof(DWORD)) {
                WG_WLAN_RADIO_STATE *rs = (WG_WLAN_RADIO_STATE *)pData;
                if (rs->dwNumberOfPhys > 0 && rs->dwNumberOfPhys <= WG_WLAN_MAX_PHY_INDEX) {
                    phyCount = rs->dwNumberOfPhys;
                }
            }
            if (pData) pWlanFreeMemory(pData);

            for (DWORD p = 0; p < phyCount; p++) {
                WG_WLAN_PHY_RADIO_STATE stateOff;
                ZeroMemory(&stateOff, sizeof(stateOff));
                stateOff.dwPhyIndex = p;
                stateOff.dot11SoftwareRadioState = WG_DOT11_RADIO_STATE_OFF;
                if (pWlanSetInterface(hWlan, &guids[i], WG_WLAN_INTF_OPCODE_RADIO_STATE,
                                      sizeof(stateOff), &stateOff, NULL) == ERROR_SUCCESS) {
                    turnedOff++;
                }
            }
        }
    }
    LeaveCriticalSection(&g_cs);
    return turnedOff;
}

BOOL WifiTurnOffSwitch(WCHAR *outDetail, size_t cchDetail) {
    if (g_mockEnabled) {
        g_mockRadioOffUntil = GetTickCount64() + 6000;
    }

    INT32 access = -1;
    int wifiRadios = 0;
    int winrtOff = TurnOffRadiosWinRT(&access, &wifiRadios);
    int wlanOff = TurnOffRadiosWlanApi();

    if (winrtOff > 0 || wlanOff > 0) {
        wcsncpy(outDetail, L"已立即关闭 Windows Wi-Fi 开关", cchDetail - 1);
        outDetail[cchDetail - 1] = L'\0';
        return TRUE;
    }
    if (g_mockEnabled) {
        wcsncpy(outDetail, L"已执行关闭 Windows Wi-Fi 开关指令 (模拟模式)", cchDetail - 1);
        outDetail[cchDetail - 1] = L'\0';
        return TRUE;
    }
    if (access == 2 || access == 3) {
        wcsncpy(outDetail, L"系统拒绝修改 Wi-Fi 开关状态（权限受限）", cchDetail - 1);
        outDetail[cchDetail - 1] = L'\0';
        return FALSE;
    }
    wcsncpy(outDetail, L"未检测到可控制的无线网卡硬件", cchDetail - 1);
    outDetail[cchDetail - 1] = L'\0';
    return FALSE;
}

/* --------------------------------------------------------------------------
 * Process scanner (CreateToolhelp32Snapshot)
 * -------------------------------------------------------------------------- */
static BOOL MatchExeRule(const WCHAR *exeFile, DWORD pid, const WCHAR *rule) {
    if (!rule || !rule[0]) return FALSE;
    BOOL hasSlash = (wcschr(rule, L'\\') != NULL || wcschr(rule, L'/') != NULL);
    if (hasSlash) {
        const WCHAR *base = PathBaseNameW(rule);
        if (_wcsicmp(exeFile, base) != 0) return FALSE;
        HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
        if (!hProc) {
            /* Elevated target process: accept basename match */
            return TRUE;
        }
        WCHAR fullPath[MAX_PATH * 2];
        DWORD len = (DWORD)_countof(fullPath);
        BOOL ok = QueryFullProcessImageNameW(hProc, 0, fullPath, &len);
        CloseHandle(hProc);
        if (!ok) return TRUE;
        return _wcsicmp(fullPath, rule) == 0;
    }

    if (_wcsicmp(exeFile, rule) == 0) return TRUE;
    if (wcschr(rule, L'.') == NULL) {
        WCHAR withExt[WG_MAX_NAME];
        _snwprintf(withExt, _countof(withExt), L"%s.exe", rule);
        withExt[_countof(withExt) - 1] = L'\0';
        if (_wcsicmp(exeFile, withExt) == 0) return TRUE;
    }
    return FALSE;
}

int ProcessScanConfigured(const WCHAR apps[][WG_MAX_NAME], int appCount,
                          WCHAR *outSummary, size_t cchSummary) {
    if (outSummary && cchSummary > 0) outSummary[0] = L'\0';
    if (appCount <= 0) return 0;

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;

    DWORD selfPid = GetCurrentProcessId();
    BOOL ruleMatched[WG_MAX_RULES];
    ZeroMemory(ruleMatched, sizeof(ruleMatched));
    int matchedCount = 0;

    PROCESSENTRY32W pe;
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            if (pe.th32ProcessID == 0 || pe.th32ProcessID == 4 || pe.th32ProcessID == selfPid) {
                continue;
            }
            for (int i = 0; i < appCount && i < WG_MAX_RULES; i++) {
                if (ruleMatched[i]) continue;
                if (MatchExeRule(pe.szExeFile, pe.th32ProcessID, apps[i])) {
                    ruleMatched[i] = TRUE;
                    matchedCount++;
                    if (outSummary && cchSummary > 0) {
                        if (matchedCount <= 4) {
                            WCHAR entry[WG_MAX_NAME + 32];
                            _snwprintf(entry, _countof(entry), L"%s%s (PID: %lu)",
                                       (matchedCount > 1) ? L", " : L"",
                                       pe.szExeFile, (unsigned long)pe.th32ProcessID);
                            entry[_countof(entry) - 1] = L'\0';
                            size_t cur = wcslen(outSummary);
                            if (cur + wcslen(entry) + 8 < cchSummary) {
                                wcscat(outSummary, entry);
                            }
                        } else if (matchedCount == 5) {
                            size_t cur = wcslen(outSummary);
                            if (cur + 4 < cchSummary) wcscat(outSummary, L" 等");
                        }
                    }
                }
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    return matchedCount;
}

int ProcessTerminateConfigured(const WCHAR apps[][WG_MAX_NAME], int appCount,
                               WCHAR *outSummary, size_t cchSummary,
                               int *outKilledCount, int *outFailedCount) {
    if (outSummary && cchSummary > 0) outSummary[0] = L'\0';
    if (outKilledCount) *outKilledCount = 0;
    if (outFailedCount) *outFailedCount = 0;
    if (appCount <= 0) return 0;

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return 0;

    DWORD selfPid = GetCurrentProcessId();
    BOOL ruleShown[WG_MAX_RULES];
    ZeroMemory(ruleShown, sizeof(ruleShown));
    int shownRules = 0;
    int killed = 0;
    int failed = 0;

    PROCESSENTRY32W pe;
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            if (pe.th32ProcessID == 0 || pe.th32ProcessID == 4 || pe.th32ProcessID == selfPid) {
                continue;
            }
            for (int i = 0; i < appCount && i < WG_MAX_RULES; i++) {
                if (MatchExeRule(pe.szExeFile, pe.th32ProcessID, apps[i])) {
                    HANDLE hProc = OpenProcess(PROCESS_TERMINATE, FALSE, pe.th32ProcessID);
                    BOOL ok = FALSE;
                    if (hProc) {
                        ok = TerminateProcess(hProc, 1);
                        CloseHandle(hProc);
                    }
                    if (ok) killed++;
                    else failed++;

                    if (!ruleShown[i]) {
                        ruleShown[i] = TRUE;
                        shownRules++;
                        if (outSummary && cchSummary > 0) {
                            if (shownRules <= 4) {
                                WCHAR entry[WG_MAX_NAME + 32];
                                _snwprintf(entry, _countof(entry), L"%s%s (PID: %lu)",
                                           (shownRules > 1) ? L", " : L"",
                                           pe.szExeFile, (unsigned long)pe.th32ProcessID);
                                entry[_countof(entry) - 1] = L'\0';
                                size_t cur = wcslen(outSummary);
                                if (cur + wcslen(entry) + 8 < cchSummary) {
                                    wcscat(outSummary, entry);
                                }
                            } else if (shownRules == 5) {
                                size_t cur = wcslen(outSummary);
                                if (cur + 4 < cchSummary) wcscat(outSummary, L" 等");
                            }
                        }
                    }
                    break; /* Avoid double-counting the same PID against multiple rules */
                }
            }
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    if (outKilledCount) *outKilledCount = killed;
    if (outFailedCount) *outFailedCount = failed;
    return killed + failed;
}

static BOOL IsNoisySystemExe(const WCHAR *name) {
    static const WCHAR *const kSkip[] = {
        L"[System Process]", L"System", L"Registry", L"Secure System",
        L"Memory Compression", L"smss.exe", L"csrss.exe", L"wininit.exe",
        L"services.exe", L"lsass.exe", L"lsaiso.exe", L"winlogon.exe",
        L"fontdrvhost.exe", L"dwm.exe", L"svchost.exe", L"conhost.exe",
        L"sihost.exe", L"taskhostw.exe", L"RuntimeBroker.exe", L"ctfmon.exe",
        L"dllhost.exe", L"WmiPrvSE.exe", L"spoolsv.exe", L"audiodg.exe",
        L"AggregatorHost.exe", L"SearchHost.exe", L"StartMenuExperienceHost.exe",
        L"ShellExperienceHost.exe", L"TextInputHost.exe", L"smartscreen.exe",
        L"SecurityHealthSystray.exe", L"SecurityHealthService.exe",
        L"MsMpEng.exe", L"NisSrv.exe", L"dasHost.exe", L"WUDFHost.exe",
        L"LsaIso.exe", L"SgrmBroker.exe", L"unsecapp.exe", L"sppsvc.exe"
    };
    for (size_t i = 0; i < _countof(kSkip); i++) {
        if (_wcsicmp(name, kSkip[i]) == 0) return TRUE;
    }
    return FALSE;
}

void ProcessListRunningExes(BOOL includeSystem, NameList *out) {
    ZeroMemory(out, sizeof(*out));
    WCHAR selfPath[MAX_PATH] = {0};
    GetModuleFileNameW(NULL, selfPath, MAX_PATH);
    const WCHAR *selfExe = PathBaseNameW(selfPath);

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;

    PROCESSENTRY32W pe;
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            if (pe.th32ProcessID == 0 || pe.th32ProcessID == 4) continue;
            if (_wcsicmp(pe.szExeFile, selfExe) == 0) continue;
            if (!includeSystem && IsNoisySystemExe(pe.szExeFile)) continue;
            NameListAddUnique(out, pe.szExeFile);
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    if (out->count > 1) {
        qsort(out->items, (size_t)out->count, sizeof(out->items[0]), CmpNameEntry);
    }
}

static BOOL QueryPidImagePath(DWORD pid, WCHAR *outPath, size_t cchOut) {
    if (!outPath || cchOut == 0) return FALSE;
    outPath[0] = L'\0';
    HANDLE hProc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid);
    if (!hProc) return FALSE;
    DWORD len = (DWORD)cchOut;
    BOOL ok = QueryFullProcessImageNameW(hProc, 0, outPath, &len);
    CloseHandle(hProc);
    if (!ok) {
        outPath[0] = L'\0';
        return FALSE;
    }
    return TRUE;
}

static int CmpProcessItem(const void *a, const void *b) {
    const ProcessItem *x = (const ProcessItem *)a;
    const ProcessItem *y = (const ProcessItem *)b;
    return _wcsicmp(x->name, y->name);
}

void ProcessListRunningWithPaths(BOOL includeSystem, ProcessList *out) {
    ZeroMemory(out, sizeof(*out));
    WCHAR selfPath[MAX_PATH] = {0};
    GetModuleFileNameW(NULL, selfPath, MAX_PATH);
    const WCHAR *selfExe = PathBaseNameW(selfPath);

    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap == INVALID_HANDLE_VALUE) return;

    PROCESSENTRY32W pe;
    pe.dwSize = sizeof(pe);
    if (Process32FirstW(snap, &pe)) {
        do {
            if (pe.th32ProcessID == 0 || pe.th32ProcessID == 4) continue;
            if (_wcsicmp(pe.szExeFile, selfExe) == 0) continue;
            if (!includeSystem && IsNoisySystemExe(pe.szExeFile)) continue;

            int existing = -1;
            for (int i = 0; i < out->count; i++) {
                if (_wcsicmp(out->items[i].name, pe.szExeFile) == 0) {
                    existing = i;
                    break;
                }
            }
            if (existing >= 0) {
                if (!out->items[existing].exePath[0]) {
                    QueryPidImagePath(pe.th32ProcessID, out->items[existing].exePath, MAX_PATH);
                }
                continue;
            }
            if (out->count >= WG_MAX_RULES) continue;
            ProcessItem *it = &out->items[out->count++];
            wcsncpy(it->name, pe.szExeFile, _countof(it->name) - 1);
            it->name[_countof(it->name) - 1] = L'\0';
            QueryPidImagePath(pe.th32ProcessID, it->exePath, MAX_PATH);
        } while (Process32NextW(snap, &pe));
    }
    CloseHandle(snap);
    if (out->count > 1) {
        qsort(out->items, (size_t)out->count, sizeof(out->items[0]), CmpProcessItem);
    }
}

static BOOL QueryAppPathsKey(HKEY root, const WCHAR *exeName, WCHAR *outPath, size_t cchOut) {
    WCHAR subKey[MAX_PATH + 64];
    _snwprintf(subKey, _countof(subKey),
               L"SOFTWARE\\Microsoft\\Windows\\CurrentVersion\\App Paths\\%s", exeName);
    subKey[_countof(subKey) - 1] = L'\0';

    HKEY hKey = NULL;
    if (RegOpenKeyExW(root, subKey, 0, KEY_READ, &hKey) != ERROR_SUCCESS) return FALSE;
    WCHAR raw[MAX_PATH * 2];
    DWORD sz = sizeof(raw);
    DWORD type = 0;
    BOOL ok = FALSE;
    if (RegQueryValueExW(hKey, L"", NULL, &type, (LPBYTE)raw, &sz) == ERROR_SUCCESS &&
        (type == REG_SZ || type == REG_EXPAND_SZ) && raw[0]) {
        WCHAR expanded[MAX_PATH * 2];
        if (type == REG_EXPAND_SZ) {
            ExpandEnvironmentStringsW(raw, expanded, _countof(expanded));
        } else {
            wcsncpy(expanded, raw, _countof(expanded) - 1);
            expanded[_countof(expanded) - 1] = L'\0';
        }
        TrimInPlaceW(expanded);
        size_t len = wcslen(expanded);
        if (len >= 2 && expanded[0] == L'"' && expanded[len - 1] == L'"') {
            expanded[len - 1] = L'\0';
            wmemmove(expanded, expanded + 1, len - 1);
        }
        if (expanded[0] && GetFileAttributesW(expanded) != INVALID_FILE_ATTRIBUTES) {
            wcsncpy(outPath, expanded, cchOut - 1);
            outPath[cchOut - 1] = L'\0';
            ok = TRUE;
        }
    }
    RegCloseKey(hKey);
    return ok;
}

BOOL ProcessResolveExePath(const WCHAR *appRule, WCHAR *outPath, size_t cchOut) {
    if (!outPath || cchOut == 0) return FALSE;
    outPath[0] = L'\0';
    if (!appRule || !appRule[0]) return FALSE;

    /* Tier 1: Direct path */
    if (wcschr(appRule, L'\\') != NULL || wcschr(appRule, L'/') != NULL) {
        if (GetFileAttributesW(appRule) != INVALID_FILE_ATTRIBUTES) {
            wcsncpy(outPath, appRule, cchOut - 1);
            outPath[cchOut - 1] = L'\0';
            return TRUE;
        }
        appRule = PathBaseNameW(appRule);
    }

    WCHAR exeName[WG_MAX_NAME];
    if (wcschr(appRule, L'.') == NULL) {
        _snwprintf(exeName, _countof(exeName), L"%s.exe", appRule);
    } else {
        wcsncpy(exeName, appRule, _countof(exeName) - 1);
    }
    exeName[_countof(exeName) - 1] = L'\0';

    /* Tier 2: Running process scan */
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
    if (snap != INVALID_HANDLE_VALUE) {
        PROCESSENTRY32W pe;
        pe.dwSize = sizeof(pe);
        BOOL found = FALSE;
        if (Process32FirstW(snap, &pe)) {
            do {
                if (pe.th32ProcessID == 0 || pe.th32ProcessID == 4) continue;
                if (_wcsicmp(pe.szExeFile, exeName) == 0) {
                    if (QueryPidImagePath(pe.th32ProcessID, outPath, cchOut)) {
                        found = TRUE;
                        break;
                    }
                }
            } while (Process32NextW(snap, &pe));
        }
        CloseHandle(snap);
        if (found) return TRUE;
    }

    /* Tier 3: Windows App Paths registry */
    if (QueryAppPathsKey(HKEY_CURRENT_USER, exeName, outPath, cchOut)) return TRUE;
    if (QueryAppPathsKey(HKEY_LOCAL_MACHINE, exeName, outPath, cchOut)) return TRUE;

    /* Tier 4: PATH / System32 search */
    if (SearchPathW(NULL, exeName, NULL, (DWORD)cchOut, outPath, NULL) > 0) {
        return TRUE;
    }
    outPath[0] = L'\0';
    return FALSE;
}

/* --------------------------------------------------------------------------
 * Automated self-test diagnostics (--self-test <report_path>)
 * -------------------------------------------------------------------------- */
int WifiRunSelfTest(const WCHAR *reportPath) {
    WifiCoreInit();
    WCHAR buf[4096];
    size_t pos = 0;

    /* 1. WLAN API dynamic load check */
    EnsureWlanLoaded();
    DWORD wlanErr = ERROR_SUCCESS;
    EnterCriticalSection(&g_cs);
    HANDLE hWlan = EnsureWlanHandleLocked(&wlanErr);
    LeaveCriticalSection(&g_cs);
    pos += (size_t)_snwprintf(buf + pos, _countof(buf) - pos,
        L"wlanapi_loaded=%d\nwlan_scan_api_loaded=%d\nwlan_open_err=%lu\nwlan_handle_ok=%d\n",
        g_hWlanDll != NULL ? 1 : 0,
        (pWlanScan != NULL && pWlanGetAvailableNetworkList != NULL) ? 1 : 0,
        (unsigned long)wlanErr, hWlan != NULL ? 1 : 0);

    /* 2. Adapter & INetworkListManager check */
    GUID guids[16];
    BOOL anyUp = FALSE, anyPresent = FALSE;
    int guidCount = CollectWifiAdapterGuids(guids, 16, &anyUp, &anyPresent);
    WifiStatus st;
    WifiQueryCurrent(&st);
    pos += (size_t)_snwprintf(buf + pos, _countof(buf) - pos,
        L"wifi_adapter_present=%d\nwifi_adapter_up=%d\nwifi_guid_count=%d\n"
        L"location_denied=%d\nconnected=%d\nssid=%s\n",
        anyPresent ? 1 : 0, anyUp ? 1 : 0, guidCount,
        st.locationDenied ? 1 : 0, st.connected ? 1 : 0, st.ssid);

    NameList known;
    WifiListKnownNames(&known);
    pos += (size_t)_snwprintf(buf + pos, _countof(buf) - pos,
        L"nlm_known_networks_count=%d\n", known.count);
    for (int i = 0; i < known.count && i < 5; i++) {
        pos += (size_t)_snwprintf(buf + pos, _countof(buf) - pos,
            L"nlm_net_%d=%s\n", i, known.items[i]);
    }

    /* 3. WinRT Radio API read-only check (RequestAccessAsync + GetRadiosAsync) */
    EnsureCombaseLoaded();
    INT32 accessStatus = -1;
    UINT32 radioCount = 0;
    UINT32 wifiRadioCount = 0;
    BOOL winrtOk = FALSE;
    if (pRoInitialize && pRoGetActivationFactory && pWindowsCreateString && pWindowsDeleteString) {
        pRoInitialize(1 /* RO_INIT_MULTITHREADED */);
        WG_HSTRING hCls = NULL;
        const WCHAR *cls = L"Windows.Devices.Radios.Radio";
        if (SUCCEEDED(pWindowsCreateString(cls, (UINT32)wcslen(cls), &hCls)) && hCls) {
            WgIRadioStatics *pStatics = NULL;
            if (SUCCEEDED(pRoGetActivationFactory(hCls, &WG_IID_IRadioStatics, (void **)&pStatics)) && pStatics) {
                WgIAsyncOp *pAccOp = NULL;
                if (SUCCEEDED(pStatics->lpVtbl->RequestAccessAsync(pStatics, &pAccOp)) && pAccOp) {
                    if (AwaitWinRtOp(pAccOp, 2000)) {
                        if (SUCCEEDED(pAccOp->lpVtbl->GetResults(pAccOp, &accessStatus))) {
                            winrtOk = TRUE;
                        }
                    }
                    CloseWinRtOp(pAccOp);
                    pAccOp->lpVtbl->Release(pAccOp);
                }
                WgIAsyncOp *pListOp = NULL;
                if (SUCCEEDED(pStatics->lpVtbl->GetRadiosAsync(pStatics, &pListOp)) && pListOp) {
                    if (AwaitWinRtOp(pListOp, 3000)) {
                        WgIVectorView *pVec = NULL;
                        if (SUCCEEDED(pListOp->lpVtbl->GetResults(pListOp, &pVec)) && pVec) {
                            if (SUCCEEDED(pVec->lpVtbl->get_Size(pVec, &radioCount))) {
                                for (UINT32 i = 0; i < radioCount; i++) {
                                    IUnknown *pItem = NULL;
                                    if (SUCCEEDED(pVec->lpVtbl->GetAt(pVec, i, (void **)&pItem)) && pItem) {
                                        WgIRadio *pRadio = NULL;
                                        if (SUCCEEDED(pItem->lpVtbl->QueryInterface(pItem, &WG_IID_IRadio, (void **)&pRadio)) && pRadio) {
                                            INT32 kind = 0;
                                            if (SUCCEEDED(pRadio->lpVtbl->get_Kind(pRadio, &kind)) && kind == 1) {
                                                wifiRadioCount++;
                                            }
                                            pRadio->lpVtbl->Release(pRadio);
                                        }
                                        pItem->lpVtbl->Release(pItem);
                                    }
                                }
                            }
                            pVec->lpVtbl->Release(pVec);
                        }
                    }
                    CloseWinRtOp(pListOp);
                    pListOp->lpVtbl->Release(pListOp);
                }
                pStatics->lpVtbl->Release(pStatics);
            }
            pWindowsDeleteString(hCls);
        }
    }
    pos += (size_t)_snwprintf(buf + pos, _countof(buf) - pos,
        L"winrt_radio_ok=%d\nwinrt_access_status=%d\nwinrt_radio_count=%u\nwinrt_wifi_radio_count=%u\n",
        winrtOk ? 1 : 0, (int)accessStatus, (unsigned)radioCount, (unsigned)wifiRadioCount);

    /* 4. Toolhelp32 process scan check */
    NameList procs;
    ProcessListRunningExes(TRUE, &procs);
    WCHAR testApps[1][WG_MAX_NAME];
    wcscpy(testApps[0], L"System");
    WCHAR matchSummary[256];
    int matchN = ProcessScanConfigured(testApps, 1, matchSummary, _countof(matchSummary));
    pos += (size_t)_snwprintf(buf + pos, _countof(buf) - pos,
        L"process_unique_count=%d\nprocess_scan_check_ok=%d\n",
        procs.count, procs.count > 5 ? 1 : 0);
    (void)matchN;

    /* Write UTF-8 report */
    int utf8Len = WideCharToMultiByte(CP_UTF8, 0, buf, -1, NULL, 0, NULL, NULL);
    if (utf8Len > 1) {
        char *utf8 = (char *)malloc((size_t)utf8Len);
        if (utf8) {
            WideCharToMultiByte(CP_UTF8, 0, buf, -1, utf8, utf8Len, NULL, NULL);
            HANDLE hFile = CreateFileW(reportPath, GENERIC_WRITE, 0, NULL,
                                       CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
            if (hFile != INVALID_HANDLE_VALUE) {
                DWORD written = 0;
                WriteFile(hFile, utf8, (DWORD)(utf8Len - 1), &written, NULL);
                CloseHandle(hFile);
            }
            free(utf8);
        }
    }
    WifiCoreShutdown();
    return 0;
}
