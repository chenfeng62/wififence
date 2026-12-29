$ErrorActionPreference = 'Stop'

$exe = "c:\Code\1\output\wififence.exe"
$tempDir = "c:\Code\1\temp"
$objdump = "c:\Code\1\tool\w64devkit\bin\objdump.exe"
$selfTestFile = Join-Path $tempDir "selftest.txt"
$testCfg = Join-Path $tempDir "e2e_test.cfg"

Write-Host "=== 1. Binary Size & DLL Dependency Check ==="
if (-not (Test-Path $exe)) { throw "Missing deliverable: $exe" }
$size = (Get-Item $exe).Length
Write-Host ("Size: {0} bytes ({1:N1} KB)" -f $size, ($size / 1024))
if ($size -ge 260 * 1024) {
    throw "Executable too large: $size bytes (expected < 260 KB including 256x256 HD PNG icon)"
}
$dlls = & $objdump -p $exe | Select-String "DLL Name:" | ForEach-Object { ($_ -replace '.*DLL Name:\s*', '').Trim() }
Write-Host "Imported DLLs:"
$dlls | ForEach-Object { Write-Host "  - $_" }
$badDlls = $dlls | Where-Object { $_ -match "wlanapi|libgcc|libstdc|libwinpthread|ucrtbase" }
if ($badDlls) {
    throw "Forbidden DLL imports found: $($badDlls -join ', ')"
}

Write-Host "=== 2. Real OS API Self-Test (--self-test) ==="
if (Test-Path $selfTestFile) { Remove-Item $selfTestFile -Force }
$stProc = Start-Process -FilePath $exe -ArgumentList @("--self-test", $selfTestFile) -Wait -PassThru
if ($stProc.ExitCode -ne 0) { throw "--self-test exited with code $($stProc.ExitCode)" }
if (-not (Test-Path $selfTestFile)) { throw "Self-test report not created!" }
$report = Get-Content $selfTestFile -Raw -Encoding UTF8
Write-Host $report
if ($report -notmatch "wlan_scan_api_loaded=1") { throw "WLAN scan APIs (WlanScan / WlanGetAvailableNetworkList) failed to resolve!" }
if ($report -notmatch "winrt_radio_ok=1") { throw "WinRT Radio API check failed!" }
if ($report -notmatch "winrt_access_status=1") { throw "WinRT Radio RequestAccessAsync did not return Allowed (1)!" }
if ($report -notmatch "process_scan_check_ok=1") { throw "Process scan check failed!" }

Write-Host "=== 3. End-to-End Live GUI + Trigger + Alert Popup + Memory Check ==="
$cfgText = "enabled=1`r`nminimize_to_tray=1`r`nwifi=Corp_Secret_WiFi`r`napp=ping.exe`r`n"
[System.IO.File]::WriteAllText($testCfg, $cfgText, (New-Object System.Text.UTF8Encoding($false)))

$winHelper = @"
using System;
using System.Text;
using System.Collections.Generic;
using System.Runtime.InteropServices;

public static class WgWinHelper {
    public delegate bool EnumChildProc(IntPtr hWnd, IntPtr lParam);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern IntPtr FindWindowW(string lpClassName, string lpWindowName);
    [DllImport("user32.dll")]
    public static extern bool EnumChildWindows(IntPtr hWndParent, EnumChildProc lpEnumFunc, IntPtr lParam);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern int GetWindowTextW(IntPtr hWnd, StringBuilder lpString, int nMaxCount);
    [DllImport("user32.dll")]
    public static extern bool IsWindowVisible(IntPtr hWnd);
    [DllImport("user32.dll")]
    public static extern bool PostMessageW(IntPtr hWnd, uint Msg, IntPtr wParam, IntPtr lParam);
    [DllImport("user32.dll")]
    public static extern int GetWindowLongW(IntPtr hWnd, int nIndex);
    [DllImport("user32.dll")]
    public static extern IntPtr GetDlgItem(IntPtr hDlg, int nIDDlgItem);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern IntPtr SendMessageW(IntPtr hWnd, uint Msg, IntPtr wParam, IntPtr lParam);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern IntPtr SendMessageW(IntPtr hWnd, uint Msg, IntPtr wParam, StringBuilder lParam);
    [DllImport("user32.dll", CharSet = CharSet.Unicode)]
    public static extern IntPtr SendMessageW(IntPtr hWnd, uint Msg, IntPtr wParam, string lParam);
    [DllImport("user32.dll")]
    public static extern uint GetWindowThreadProcessId(IntPtr hWnd, out uint lpdwProcessId);
    [DllImport("kernel32.dll")]
    public static extern IntPtr OpenProcess(uint dwDesiredAccess, bool bInheritHandle, uint dwProcessId);
    [DllImport("kernel32.dll")]
    public static extern bool CloseHandle(IntPtr hObject);
    [DllImport("kernel32.dll")]
    public static extern IntPtr VirtualAllocEx(IntPtr hProcess, IntPtr lpAddress, UIntPtr dwSize, uint flAllocationType, uint flProtect);
    [DllImport("kernel32.dll")]
    public static extern bool VirtualFreeEx(IntPtr hProcess, IntPtr lpAddress, UIntPtr dwSize, uint dwFreeType);
    [DllImport("kernel32.dll")]
    public static extern bool WriteProcessMemory(IntPtr hProcess, IntPtr lpBaseAddress, byte[] lpBuffer, UIntPtr nSize, out UIntPtr lpNumberOfBytesWritten);
    [DllImport("kernel32.dll")]
    public static extern bool ReadProcessMemory(IntPtr hProcess, IntPtr lpBaseAddress, byte[] lpBuffer, UIntPtr nSize, out UIntPtr lpNumberOfBytesRead);

    public static string GetText(IntPtr hWnd) {
        var sb = new StringBuilder(512);
        GetWindowTextW(hWnd, sb, sb.Capacity);
        return sb.ToString();
    }

    public static void SetEditText(IntPtr hEdit, string text) {
        SendMessageW(hEdit, 0x000C, IntPtr.Zero, text);
    }

    public static string[] ReadListViewItems(IntPtr hList) {
        int count = (int)SendMessageW(hList, 0x1004, IntPtr.Zero, IntPtr.Zero); // LVM_GETITEMCOUNT
        if (count <= 0) return new string[0];
        uint pid;
        GetWindowThreadProcessId(hList, out pid);
        IntPtr hProc = OpenProcess(0x0038, false, pid); // VM_OPERATION | VM_READ | VM_WRITE
        if (hProc == IntPtr.Zero) throw new InvalidOperationException("OpenProcess failed");
        try {
            int lviSize = 88; // x64 LVITEMW size
            int textBytes = 512 * 2;
            IntPtr mem = VirtualAllocEx(hProc, IntPtr.Zero, (UIntPtr)(lviSize + textBytes), 0x3000, 0x04);
            if (mem == IntPtr.Zero) throw new InvalidOperationException("VirtualAllocEx failed");
            try {
                IntPtr textPtr = IntPtr.Add(mem, lviSize);
                var results = new List<string>();
                byte[] lvi = new byte[lviSize];
                byte[] textBuf = new byte[textBytes];
                for (int i = 0; i < count; i++) {
                    Array.Clear(lvi, 0, lvi.Length);
                    BitConverter.GetBytes(1).CopyTo(lvi, 0);              // mask = LVIF_TEXT
                    BitConverter.GetBytes(i).CopyTo(lvi, 4);              // iItem
                    BitConverter.GetBytes(textPtr.ToInt64()).CopyTo(lvi, 24); // pszText (x64 offset 24)
                    BitConverter.GetBytes(512).CopyTo(lvi, 32);           // cchTextMax (x64 offset 32)
                    UIntPtr written;
                    WriteProcessMemory(hProc, mem, lvi, (UIntPtr)lvi.Length, out written);
                    SendMessageW(hList, 0x1073, (IntPtr)i, mem);          // LVM_GETITEMTEXTW
                    UIntPtr read;
                    ReadProcessMemory(hProc, textPtr, textBuf, (UIntPtr)textBuf.Length, out read);
                    string s = Encoding.Unicode.GetString(textBuf);
                    int nul = s.IndexOf('\0');
                    if (nul >= 0) s = s.Substring(0, nul);
                    results.Add(s);
                }
                return results.ToArray();
            } finally {
                VirtualFreeEx(hProc, mem, UIntPtr.Zero, 0x8000);
            }
        } finally {
            CloseHandle(hProc);
        }
    }

    public static void ToggleListViewRow(IntPtr hList, int rowIndex) {
        uint pid;
        GetWindowThreadProcessId(hList, out pid);
        IntPtr hProc = OpenProcess(0x0038, false, pid);
        if (hProc == IntPtr.Zero) throw new InvalidOperationException("OpenProcess failed");
        int x = 12, y = 12;
        try {
            IntPtr mem = VirtualAllocEx(hProc, IntPtr.Zero, (UIntPtr)16, 0x3000, 0x04);
            if (mem != IntPtr.Zero) {
                try {
                    byte[] rc = new byte[16];
                    BitConverter.GetBytes(0).CopyTo(rc, 0); // LVIR_BOUNDS
                    UIntPtr written;
                    WriteProcessMemory(hProc, mem, rc, (UIntPtr)16, out written);
                    SendMessageW(hList, 0x100E, (IntPtr)rowIndex, mem); // LVM_GETITEMRECT
                    UIntPtr read;
                    ReadProcessMemory(hProc, mem, rc, (UIntPtr)16, out read);
                    int left = BitConverter.ToInt32(rc, 0);
                    int top = BitConverter.ToInt32(rc, 4);
                    int bottom = BitConverter.ToInt32(rc, 12);
                    x = left + 10;
                    y = (top + bottom) / 2;
                } finally {
                    VirtualFreeEx(hProc, mem, UIntPtr.Zero, 0x8000);
                }
            }
        } finally {
            CloseHandle(hProc);
        }
        IntPtr lParam = (IntPtr)((y << 16) | (x & 0xFFFF));
        PostMessageW(hList, 0x0201, (IntPtr)1, lParam); // WM_LBUTTONDOWN
        PostMessageW(hList, 0x0202, IntPtr.Zero, lParam); // WM_LBUTTONUP
    }

    public static int[] ReadListViewImageIndices(IntPtr hList) {
        int count = (int)SendMessageW(hList, 0x1004, IntPtr.Zero, IntPtr.Zero); // LVM_GETITEMCOUNT
        if (count <= 0) return new int[0];
        uint pid;
        GetWindowThreadProcessId(hList, out pid);
        IntPtr hProc = OpenProcess(0x0038, false, pid);
        if (hProc == IntPtr.Zero) throw new InvalidOperationException("OpenProcess failed");
        try {
            int lviSize = 88;
            IntPtr mem = VirtualAllocEx(hProc, IntPtr.Zero, (UIntPtr)lviSize, 0x3000, 0x04);
            if (mem == IntPtr.Zero) throw new InvalidOperationException("VirtualAllocEx failed");
            try {
                var results = new int[count];
                byte[] lvi = new byte[lviSize];
                for (int i = 0; i < count; i++) {
                    Array.Clear(lvi, 0, lvi.Length);
                    BitConverter.GetBytes(2).CopyTo(lvi, 0); // mask = LVIF_IMAGE
                    BitConverter.GetBytes(i).CopyTo(lvi, 4); // iItem
                    UIntPtr written;
                    WriteProcessMemory(hProc, mem, lvi, (UIntPtr)lvi.Length, out written);
                    SendMessageW(hList, 0x104B, IntPtr.Zero, mem); // LVM_GETITEMW
                    UIntPtr read;
                    ReadProcessMemory(hProc, mem, lvi, (UIntPtr)lvi.Length, out read);
                    results[i] = BitConverter.ToInt32(lvi, 36); // iImage (x64 offset 36)
                }
                return results;
            } finally {
                VirtualFreeEx(hProc, mem, UIntPtr.Zero, 0x8000);
            }
        } finally {
            CloseHandle(hProc);
        }
    }

    public static void SelectListViewRow(IntPtr hList, int rowIndex, bool selected) {
        uint pid;
        GetWindowThreadProcessId(hList, out pid);
        IntPtr hProc = OpenProcess(0x0038, false, pid);
        if (hProc == IntPtr.Zero) throw new InvalidOperationException("OpenProcess failed");
        try {
            int lviSize = 88;
            IntPtr mem = VirtualAllocEx(hProc, IntPtr.Zero, (UIntPtr)lviSize, 0x3000, 0x04);
            if (mem != IntPtr.Zero) {
                try {
                    byte[] lvi = new byte[lviSize];
                    BitConverter.GetBytes(8).CopyTo(lvi, 0);                    // mask = LVIF_STATE
                    BitConverter.GetBytes(selected ? 2 : 0).CopyTo(lvi, 12);   // state = LVIS_SELECTED
                    BitConverter.GetBytes(2).CopyTo(lvi, 16);                  // stateMask = LVIS_SELECTED
                    UIntPtr written;
                    WriteProcessMemory(hProc, mem, lvi, (UIntPtr)lvi.Length, out written);
                    SendMessageW(hList, 0x102B, (IntPtr)rowIndex, mem);        // LVM_SETITEMSTATE
                } finally {
                    VirtualFreeEx(hProc, mem, UIntPtr.Zero, 0x8000);
                }
            }
        } finally {
            CloseHandle(hProc);
        }
    }

    public static string[] DumpListBoxItems(IntPtr hList) {
        int count = (int)SendMessageW(hList, 0x018B, IntPtr.Zero, IntPtr.Zero);
        var list = new List<string>();
        for (int i = 0; i < count; i++) {
            var sb = new StringBuilder(512);
            SendMessageW(hList, 0x0189, (IntPtr)i, sb);
            list.Add(sb.ToString());
        }
        return list.ToArray();
    }

    [DllImport("user32.dll")]
    public static extern bool GetWindowRect(IntPtr hWnd, out RECT lpRect);
    [DllImport("user32.dll")]
    public static extern bool PrintWindow(IntPtr hWnd, IntPtr hdcBlt, uint nFlags);
    [System.Runtime.InteropServices.StructLayout(System.Runtime.InteropServices.LayoutKind.Sequential)]
    public struct RECT { public int Left, Top, Right, Bottom; }

    public static void CaptureWindow(IntPtr hWnd, string pngPath) {
        RECT r;
        GetWindowRect(hWnd, out r);
        int w = r.Right - r.Left, h = r.Bottom - r.Top;
        using (var bmp = new System.Drawing.Bitmap(w, h, System.Drawing.Imaging.PixelFormat.Format32bppArgb))
        using (var g = System.Drawing.Graphics.FromImage(bmp)) {
            IntPtr hdc = g.GetHdc();
            try { PrintWindow(hWnd, hdc, 2 /* PW_RENDERFULLCONTENT */); }
            finally { g.ReleaseHdc(hdc); }
            bmp.Save(pngPath, System.Drawing.Imaging.ImageFormat.Png);
        }
    }

    public static string DumpChildTexts(IntPtr hParent) {
        var sb = new StringBuilder();
        EnumChildWindows(hParent, (h, lp) => {
            var t = new StringBuilder(1024);
            GetWindowTextW(h, t, t.Capacity);
            if (t.Length > 0) sb.AppendLine(t.ToString());
            return true;
        }, IntPtr.Zero);
        return sb.ToString();
    }
}
"@
Add-Type -TypeDefinition $winHelper -ReferencedAssemblies System.Drawing.dll

# Ensure no stray ping/wififence
$appProc = $null
$pingProc = $null
try {
    $appProc = Start-Process -FilePath $exe -ArgumentList @("--config", $testCfg, "--mock-ssid", "Corp_Secret_WiFi") -PassThru
    $mainHwnd = [IntPtr]::Zero
    for ($i = 0; $i -lt 30; $i++) {
        Start-Sleep -Milliseconds 100
        $mainHwnd = [WgWinHelper]::FindWindowW("WifiFenceMainWnd", [NullString]::Value)
        if ($mainHwnd -ne [IntPtr]::Zero -and [WgWinHelper]::IsWindowVisible($mainHwnd)) { break }
    }
    if ($mainHwnd -eq [IntPtr]::Zero) { throw "Main window WifiFenceMainWnd did not appear!" }
    Start-Sleep -Milliseconds 300

    $appProc.Refresh()
    $wsMB = [math]::Round($appProc.WorkingSet64 / 1MB, 2)
    $pmMB = [math]::Round($appProc.PrivateMemorySize64 / 1MB, 2)
    Write-Host ("Memory: WorkingSet={0} MB, PrivateMemory={1} MB" -f $wsMB, $pmMB)

    Write-Host "Main window controls:"
    Write-Host ([WgWinHelper]::DumpChildTexts($mainHwnd))

    # --- Live Wi-Fi Scan Picker Search + Multi-Select E2E check ---
    Write-Host "Testing Wi-Fi Scan Picker (Search + Multi-Select)..."
    [void][WgWinHelper]::PostMessageW($mainHwnd, 0x0111, [IntPtr]1013, [IntPtr]::Zero)
    $pickerHwnd = [IntPtr]::Zero
    for ($i = 0; $i -lt 30; $i++) {
        Start-Sleep -Milliseconds 100
        $pickerHwnd = [WgWinHelper]::FindWindowW("WifiFencePickerWnd", [NullString]::Value)
        if ($pickerHwnd -ne [IntPtr]::Zero -and [WgWinHelper]::IsWindowVisible($pickerHwnd)) { break }
    }
    if ($pickerHwnd -eq [IntPtr]::Zero) { throw "Wi-Fi scan picker WifiFencePickerWnd did not appear!" }
    Start-Sleep -Milliseconds 200
    $listHwnd = [WgWinHelper]::GetDlgItem($pickerHwnd, 3001)
    $searchHwnd = [WgWinHelper]::GetDlgItem($pickerHwnd, 3008)
    $addBtnHwnd = [WgWinHelper]::GetDlgItem($pickerHwnd, 3004)
    if ($listHwnd -eq [IntPtr]::Zero -or $searchHwnd -eq [IntPtr]::Zero -or $addBtnHwnd -eq [IntPtr]::Zero) {
        throw "Picker ListView / Search / Add button not found!"
    }
    $scanItems = [WgWinHelper]::ReadListViewItems($listHwnd)
    Write-Host "Scanned Wi-Fi items ($($scanItems.Count)):"
    $scanItems | ForEach-Object { Write-Host "  * $_" }
    $joined = $scanItems -join "`n"
    if ($joined -notmatch "Corp_Secret_WiFi") { throw "Picker missing Corp_Secret_WiFi" }
    if ($joined -notmatch "ChinaNet-Office-5G") { throw "Picker missing ChinaNet-Office-5G" }
    if ($joined -notmatch "Guest_Free_WiFi") { throw "Picker missing Guest_Free_WiFi" }
    if ($joined -notmatch "信号") { throw "Picker missing signal percentage display" }

    # Search for "ChinaNet", verify filtered to 1 item, check it
    [WgWinHelper]::SetEditText($searchHwnd, "ChinaNet")
    Start-Sleep -Milliseconds 150
    $f1 = [WgWinHelper]::ReadListViewItems($listHwnd)
    if ($f1.Count -ne 1 -or $f1[0] -notmatch "ChinaNet-Office-5G") {
        throw "Expected 1 filtered Wi-Fi 'ChinaNet-Office-5G', got: $($f1 -join ', ')"
    }
    [WgWinHelper]::ToggleListViewRow($listHwnd, 0)
    Start-Sleep -Milliseconds 150
    $btnTxt1 = [WgWinHelper]::GetText($addBtnHwnd)
    Write-Host "After checking ChinaNet: Add button = '$btnTxt1'"
    if ($btnTxt1 -ne "添加选中 (1)") { throw "Expected '添加选中 (1)', got '$btnTxt1'" }

    # Search for "Guest", verify filtered to 1 item, check it (persists previous selection!)
    [WgWinHelper]::SetEditText($searchHwnd, "Guest")
    Start-Sleep -Milliseconds 150
    $f2 = [WgWinHelper]::ReadListViewItems($listHwnd)
    if ($f2.Count -ne 1 -or $f2[0] -notmatch "Guest_Free_WiFi") {
        throw "Expected 1 filtered Wi-Fi 'Guest_Free_WiFi', got: $($f2 -join ', ')"
    }
    [WgWinHelper]::ToggleListViewRow($listHwnd, 0)
    Start-Sleep -Milliseconds 150
    $btnTxt2 = [WgWinHelper]::GetText($addBtnHwnd)
    Write-Host "After checking Guest: Add button = '$btnTxt2'"
    if ($btnTxt2 -ne "添加选中 (2)") { throw "Expected '添加选中 (2)', got '$btnTxt2'" }

    # Click Add -> both pure SSIDs saved
    [void][WgWinHelper]::PostMessageW($pickerHwnd, 0x0111, [IntPtr]3004, [IntPtr]::Zero)
    Start-Sleep -Milliseconds 300
    $pickerStill = [WgWinHelper]::FindWindowW("WifiFencePickerWnd", [NullString]::Value)
    if ($pickerStill -ne [IntPtr]::Zero) { throw "Picker dialog did not close after clicking Add!" }
    $cfgAfter = Get-Content $testCfg -Raw -Encoding UTF8
    Write-Host "Config after adding 2 scanned Wi-Fis:`n$cfgAfter"
    if ($cfgAfter -notmatch "(?m)^wifi=ChinaNet-Office-5G\r?$") {
        throw "Expected pure SSID 'wifi=ChinaNet-Office-5G' in config!"
    }
    if ($cfgAfter -notmatch "(?m)^wifi=Guest_Free_WiFi\r?$") {
        throw "Expected pure SSID 'wifi=Guest_Free_WiFi' in config!"
    }

    # --- Live App Picker Search + Multi-Select E2E check ---
    Write-Host "Testing App Picker (Search + Multi-Select)..."
    [void][WgWinHelper]::PostMessageW($mainHwnd, 0x0111, [IntPtr]1023, [IntPtr]::Zero)
    $appPickerHwnd = [IntPtr]::Zero
    for ($i = 0; $i -lt 30; $i++) {
        Start-Sleep -Milliseconds 100
        $appPickerHwnd = [WgWinHelper]::FindWindowW("WifiFencePickerWnd", [NullString]::Value)
        if ($appPickerHwnd -ne [IntPtr]::Zero -and [WgWinHelper]::IsWindowVisible($appPickerHwnd)) { break }
    }
    if ($appPickerHwnd -eq [IntPtr]::Zero) { throw "App picker WifiFencePickerWnd did not appear!" }
    Start-Sleep -Milliseconds 150
    $aList = [WgWinHelper]::GetDlgItem($appPickerHwnd, 3001)
    $aSearch = [WgWinHelper]::GetDlgItem($appPickerHwnd, 3008)
    $aSysChk = [WgWinHelper]::GetDlgItem($appPickerHwnd, 3002)
    $aAddBtn = [WgWinHelper]::GetDlgItem($appPickerHwnd, 3004)
    # Check "显示系统进程" so list is guaranteed rich on any environment
    [void][WgWinHelper]::SendMessageW($aSysChk, 0x00F1, [IntPtr]1, [IntPtr]::Zero)
    [void][WgWinHelper]::PostMessageW($appPickerHwnd, 0x0111, [IntPtr]3002, [IntPtr]::Zero)
    Start-Sleep -Milliseconds 200
    $allApps = [WgWinHelper]::ReadListViewItems($aList)
    $appIml = [WgWinHelper]::SendMessageW($aList, 0x1002, [IntPtr]1, [IntPtr]::Zero) # LVM_GETIMAGELIST(LVSIL_SMALL)
    $appImgs = [WgWinHelper]::ReadListViewImageIndices($aList)
    $realIconCount = @($appImgs | Where-Object { $_ -gt 0 }).Count
    Write-Host "Running apps listed (with system): $($allApps.Count), ImageList=$appIml, realIcons=$realIconCount"
    if ($appIml -eq [IntPtr]::Zero) { throw "App picker ListView is missing LVSIL_SMALL ImageList!" }
    if ($realIconCount -lt 1) { throw "App picker failed to extract any real software icons (all iImage == 0)!" }
    if ($allApps.Count -lt 2) { throw "Expected at least 2 running apps in picker!" }
    $pickA = $allApps | Where-Object { $_ -ieq "svchost.exe" } | Select-Object -First 1
    $pickB = $allApps | Where-Object { $_ -ieq "csrss.exe" } | Select-Object -First 1
    if (-not $pickA) { $pickA = $allApps[0] }
    if (-not $pickB -or $pickB -ieq $pickA) { $pickB = $allApps | Where-Object { $_ -ine $pickA } | Select-Object -First 1 }

    [WgWinHelper]::SetEditText($aSearch, $pickA)
    Start-Sleep -Milliseconds 150
    $af1 = [WgWinHelper]::ReadListViewItems($aList)
    $idxA = [Array]::IndexOf($af1, $pickA)
    if ($idxA -lt 0) { throw "Filtered app list missing '$pickA'" }
    [WgWinHelper]::ToggleListViewRow($aList, $idxA)
    Start-Sleep -Milliseconds 150

    [WgWinHelper]::SetEditText($aSearch, $pickB)
    Start-Sleep -Milliseconds 150
    $af2 = [WgWinHelper]::ReadListViewItems($aList)
    $idxB = [Array]::IndexOf($af2, $pickB)
    if ($idxB -lt 0) { throw "Filtered app list missing '$pickB'" }
    [WgWinHelper]::ToggleListViewRow($aList, $idxB)
    Start-Sleep -Milliseconds 150

    $aBtnTxt = [WgWinHelper]::GetText($aAddBtn)
    Write-Host "After checking '$pickA' & '$pickB': Add button = '$aBtnTxt'"
    if ($aBtnTxt -ne "添加选中 (2)") { throw "Expected app picker '添加选中 (2)', got '$aBtnTxt'" }

    [void][WgWinHelper]::PostMessageW($appPickerHwnd, 0x0111, [IntPtr]3004, [IntPtr]::Zero)
    Start-Sleep -Milliseconds 300
    $cfgAfterApp = Get-Content $testCfg -Raw -Encoding UTF8
    Write-Host "Config after adding 2 apps:`n$cfgAfterApp"
    if ($cfgAfterApp -notmatch ("(?im)^app=" + [Regex]::Escape($pickA) + "\r?$")) {
        throw "Missing app=$pickA in config!"
    }
    if ($cfgAfterApp -notmatch ("(?im)^app=" + [Regex]::Escape($pickB) + "\r?$")) {
        throw "Missing app=$pickB in config!"
    }

    # --- Main window app icon & multi-select delete check ---
    $mainAppList = [WgWinHelper]::GetDlgItem($mainHwnd, 1020)
    $mainIml = [WgWinHelper]::SendMessageW($mainAppList, 0x1002, [IntPtr]1, [IntPtr]::Zero)
    $mainAppItems = [WgWinHelper]::ReadListViewItems($mainAppList)
    $mainAppImgs = [WgWinHelper]::ReadListViewImageIndices($mainAppList)
    $mainRealIcons = @($mainAppImgs | Where-Object { $_ -gt 0 }).Count
    Write-Host "Main app list: items=$($mainAppItems.Count), ImageList=$mainIml, imgIndices=($($mainAppImgs -join ', ')), realIcons=$mainRealIcons"
    if ($mainIml -eq [IntPtr]::Zero) { throw "Main app ListView is missing LVSIL_SMALL ImageList!" }
    if ($mainRealIcons -lt 1) { throw "Main app list failed to display any real software icons!" }
    $delIdxA = [Array]::IndexOf($mainAppItems, $pickA)
    $delIdxB = [Array]::IndexOf($mainAppItems, $pickB)
    if ($delIdxA -lt 0 -or $delIdxB -lt 0) { throw "Main app list missing newly added items!" }
    [WgWinHelper]::SelectListViewRow($mainAppList, $delIdxA, $true)
    [WgWinHelper]::SelectListViewRow($mainAppList, $delIdxB, $true)
    [void][WgWinHelper]::PostMessageW($mainHwnd, 0x0111, [IntPtr]1025, [IntPtr]::Zero)  # IDC_BTN_APP_DEL
    Start-Sleep -Milliseconds 250
    $cfgAfterDel = Get-Content $testCfg -Raw -Encoding UTF8
    if ($cfgAfterDel -match ("(?im)^app=" + [Regex]::Escape($pickA) + "\r?$") -or
        $cfgAfterDel -match ("(?im)^app=" + [Regex]::Escape($pickB) + "\r?$")) {
        throw "Multi-select delete failed! Config:`n$cfgAfterDel"
    }
    Write-Host "Main window multi-select delete & real software icons verified."

    # Restart cleanly with ping.exe rule so alert test is isolated from system processes
    [void][WgWinHelper]::PostMessageW($mainHwnd, 0x0111, [IntPtr]1033, [IntPtr]::Zero)
    if (-not $appProc.WaitForExit(3000)) { $appProc.Kill(); throw "wififence did not exit cleanly (phase 1)!" }
    [System.IO.File]::WriteAllText($testCfg, $cfgText, (New-Object System.Text.UTF8Encoding($false)))
    $appProc = Start-Process -FilePath $exe -ArgumentList @("--config", $testCfg, "--mock-ssid", "Corp_Secret_WiFi") -PassThru
    $mainHwnd = [IntPtr]::Zero
    for ($i = 0; $i -lt 30; $i++) {
        Start-Sleep -Milliseconds 100
        $mainHwnd = [WgWinHelper]::FindWindowW("WifiFenceMainWnd", [NullString]::Value)
        if ($mainHwnd -ne [IntPtr]::Zero -and [WgWinHelper]::IsWindowVisible($mainHwnd)) { break }
    }
    if ($mainHwnd -eq [IntPtr]::Zero) { throw "Main window did not reappear for alert test!" }
    Start-Sleep -Milliseconds 250

    # Launch target background process (ping.exe)
    $sw = [System.Diagnostics.Stopwatch]::StartNew()
    $pingProc = Start-Process -FilePath "ping.exe" -ArgumentList @("-n", "15", "127.0.0.1") -WindowStyle Hidden -PassThru

    $alertHwnd = [IntPtr]::Zero
    for ($i = 0; $i -lt 40; $i++) {
        Start-Sleep -Milliseconds 100
        $alertHwnd = [WgWinHelper]::FindWindowW("WifiFenceAlertWnd", [NullString]::Value)
        if ($alertHwnd -ne [IntPtr]::Zero -and [WgWinHelper]::IsWindowVisible($alertHwnd)) { break }
    }
    $sw.Stop()
    if ($alertHwnd -eq [IntPtr]::Zero) {
        throw "Alert popup WifiFenceAlertWnd did NOT appear within 4s!"
    }
    $exStyle = [WgWinHelper]::GetWindowLongW($alertHwnd, -20)
    $isTopMost = (($exStyle -band 0x8) -ne 0)
    Write-Host ("Alert popup appeared in {0} ms (TopMost={1})" -f $sw.ElapsedMilliseconds, $isTopMost)
    if (-not $isTopMost) { throw "Alert popup is missing WS_EX_TOPMOST!" }

    $alertText = [WgWinHelper]::DumpChildTexts($alertHwnd)
    Write-Host "Alert popup contents:"
    Write-Host $alertText

    if ($alertText -notmatch "Corp_Secret_WiFi") { throw "Alert text missing SSID Corp_Secret_WiFi" }
    if ($alertText -notmatch "ping\.exe") { throw "Alert text missing app ping.exe" }
    if ($alertText -notmatch "Wi-Fi") { throw "Alert text missing Wi-Fi switch off message" }

    # Dismiss alert via WM_CLOSE
    [void][WgWinHelper]::PostMessageW($alertHwnd, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    Start-Sleep -Milliseconds 150

    # Clean exit main app via WM_COMMAND IDC_BTN_EXIT (1033)
    [void][WgWinHelper]::PostMessageW($mainHwnd, 0x0111, [IntPtr]1033, [IntPtr]::Zero)
    if (-not $appProc.WaitForExit(3000)) {
        $appProc.Kill()
        throw "wififence did not exit cleanly within 3s!"
    }
    Write-Host "Phase 1 (Wi-Fi Off mode) clean exit confirmed (exit code $($appProc.ExitCode))."

    # --- Mode 2 (MODE_BLOCK_APP) + Light/Dark Skin E2E & Screenshot check ---
    Write-Host "=== 3b. Mode 2 (Block App) + Light/Dark Theme E2E Check ==="
    $blockCfg = Join-Path $tempDir "e2e_block.cfg"
    $blockCfgText = "enabled=1`r`nminimize_to_tray=1`r`nmode=1`r`ntheme=1`r`nwifi=Corp_Secret_WiFi`r`nblock_app=ping.exe`r`n"
    [System.IO.File]::WriteAllText($blockCfg, $blockCfgText, (New-Object System.Text.UTF8Encoding($false)))

    $appProc = Start-Process -FilePath $exe -ArgumentList @("--config", $blockCfg, "--mock-ssid", "Corp_Secret_WiFi") -PassThru
    $mainHwnd = [IntPtr]::Zero
    for ($i = 0; $i -lt 30; $i++) {
        Start-Sleep -Milliseconds 100
        $mainHwnd = [WgWinHelper]::FindWindowW("WifiFenceMainWnd", [NullString]::Value)
        if ($mainHwnd -ne [IntPtr]::Zero -and [WgWinHelper]::IsWindowVisible($mainHwnd)) { break }
    }
    if ($mainHwnd -eq [IntPtr]::Zero) { throw "Main window did not appear for Mode 2 test!" }
    Start-Sleep -Milliseconds 300

    # Capture Light Theme screenshot
    $lightPng = Join-Path $tempDir "preview_light.png"
    [WgWinHelper]::CaptureWindow($mainHwnd, $lightPng)
    Write-Host "Captured light skin screenshot: $lightPng"

    # Switch theme ComboBox (1041) to Dark Mode (index 2)
    $themeCombo = [WgWinHelper]::GetDlgItem($mainHwnd, 1041)
    if ($themeCombo -eq [IntPtr]::Zero) { throw "Theme ComboBox IDC_COMBO_THEME (1041) not found!" }
    [void][WgWinHelper]::SendMessageW($themeCombo, 0x014E, [IntPtr]2, [IntPtr]::Zero) # CB_SETCURSEL
    [void][WgWinHelper]::PostMessageW($mainHwnd, 0x0111, [IntPtr]((1 -shl 16) -bor 1041), $themeCombo) # CBN_SELCHANGE
    Start-Sleep -Milliseconds 300

    $blockCfgAfter = Get-Content $blockCfg -Raw -Encoding UTF8
    if ($blockCfgAfter -notmatch "(?m)^theme=2\r?$") {
        throw "Dark theme setting not persisted in config! Config:`n$blockCfgAfter"
    }
    $darkPng = Join-Path $tempDir "preview_dark.png"
    [WgWinHelper]::CaptureWindow($mainHwnd, $darkPng)
    Write-Host "Captured dark skin screenshot: $darkPng"

    # Launch target blocked process (ping.exe) -> MUST be terminated automatically!
    $sw2 = [System.Diagnostics.Stopwatch]::StartNew()
    $pingProc = Start-Process -FilePath "ping.exe" -ArgumentList @("-n", "20", "127.0.0.1") -WindowStyle Hidden -PassThru
    $killed = $pingProc.WaitForExit(3000)
    $sw2.Stop()
    if (-not $killed) {
        throw "Mode 2 (Block App) FAILED to terminate ping.exe within 3s!"
    }
    Write-Host ("Blocked app ping.exe TERMINATED automatically in {0} ms!" -f $sw2.ElapsedMilliseconds)

    $alertHwnd2 = [IntPtr]::Zero
    for ($i = 0; $i -lt 30; $i++) {
        Start-Sleep -Milliseconds 100
        $alertHwnd2 = [WgWinHelper]::FindWindowW("WifiFenceAlertWnd", [NullString]::Value)
        if ($alertHwnd2 -ne [IntPtr]::Zero -and [WgWinHelper]::IsWindowVisible($alertHwnd2)) { break }
    }
    if ($alertHwnd2 -eq [IntPtr]::Zero) { throw "Block-mode alert popup did NOT appear!" }
    $alertText2 = [WgWinHelper]::DumpChildTexts($alertHwnd2)
    Write-Host "Block-mode alert contents:`n$alertText2"
    if ($alertText2 -notmatch "Corp_Secret_WiFi" -or $alertText2 -notmatch "PING\.EXE" -or $alertText2 -notmatch "禁止") {
        throw "Block-mode alert text missing expected details!"
    }

    [void][WgWinHelper]::PostMessageW($alertHwnd2, 0x0010, [IntPtr]::Zero, [IntPtr]::Zero)
    Start-Sleep -Milliseconds 150
    [void][WgWinHelper]::PostMessageW($mainHwnd, 0x0111, [IntPtr]1033, [IntPtr]::Zero)
    if (-not $appProc.WaitForExit(3000)) {
        $appProc.Kill()
        throw "wififence did not exit cleanly (Mode 2)!"
    }
    Write-Host "Phase 2 (Block App + Skins) clean exit confirmed (exit code $($appProc.ExitCode))."
} finally {
    if ($pingProc -and -not $pingProc.HasExited) { $pingProc.Kill() }
    if ($appProc -and -not $appProc.HasExited) { $appProc.Kill() }
}

Write-Host "=== 4. Directory Audit ==="
Write-Host "--- output ---"
Get-ChildItem -Force "c:\Code\1\output" | Select-Object Name, Length
Write-Host "--- tool ---"
Get-ChildItem -Force "c:\Code\1\tool" | Select-Object Name, Length
Write-Host "--- temp ---"
Get-ChildItem -Force "c:\Code\1\temp" | Select-Object Name, Length

$outItems = @(Get-ChildItem -Force "c:\Code\1\output")
if ($outItems.Count -ne 1 -or $outItems[0].Name -ne "wififence.exe") {
    throw "output folder must contain ONLY wififence.exe!"
}
Write-Host "ALL VERIFICATION CHECKS PASSED!"
