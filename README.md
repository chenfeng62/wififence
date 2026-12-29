<p align="center">
  <img src="./assets/logo.jpg" width="160" alt="WiFiFence Logo" />
</p>

<h1 align="center">WiFiFence</h1>

<p align="center">
  一款极简轻量的 Windows Wi-Fi 应用守护工具：在连接指定受控 Wi-Fi 时，支持自动关闭系统 Wi-Fi 开关或直接禁止受限应用运行，并弹窗提醒。
</p>

<p align="center">
  <img src="https://img.shields.io/badge/Platform-Windows%2010%20%2F%2011%20(x64)-0078D6?style=flat-square" alt="Platform" />
  <img src="https://img.shields.io/badge/Language-C11%20%2F%20Win32-555555?style=flat-square" alt="Language" />
  <img src="https://img.shields.io/badge/Binary-~220%20KB-2EA44F?style=flat-square" alt="Binary" />
  <img src="https://img.shields.io/badge/License-MIT%20No--Claude-orange?style=flat-square" alt="License" />
</p>

---

## 界面预览

| 浅色主题 | 深色主题 |
| :---: | :---: |
| ![WiFiFence 浅色主题](./assets/screenshot_light.png) | ![WiFiFence 深色主题](./assets/screenshot_dark.png) |

---

## 适用场景

- **办公网络合规防护**：连接公司内网或客户现场 Wi-Fi 时，忘记关闭游戏客户端（如 Steam）、下载器、个人聊天或同步工具，防止触发企业网络审计或安全告警。
- **环境隔离**：携带个人笔记本办公，避免指定程序在受控网络环境下静默联网。

---

## 核心特性

- **极简轻量，绿色单文件**：纯 C11 + Win32 原生开发，单可执行文件仅约 **220 KB**，无 `.NET` / `VC++` / `Electron` 等外部运行时依赖，内存占用极低。
- **三种守护模式与独立双名单**：
  - **启动程序时关闭 Wi-Fi**：受控 Wi-Fi 下检测到名单内应用运行，立即关闭 Windows Wi-Fi 开关并弹窗提醒；
  - **开启 Wi-Fi 时禁止运行**：受控 Wi-Fi 下自动拦截并终止名单内应用的全部运行实例，保持 Wi-Fi 正常连接并弹窗提醒；
  - **同时启用两种模式**：两套名单同时生效（优先拦截禁运行应用，再检测关 Wi-Fi 应用），右侧双标签页独立管理。
- **秒级断网，无需管理员权限**：结合 **WinRT Radio API** 与 **Native WLAN API** 双引擎关闭 Windows Wi-Fi 开关，普通用户权限（`asInvoker`）即可执行，并弹出置顶安全提醒窗口（展示触发网络、命中进程及 PID、执行动作与时间）。
- **深色 / 浅色 / 跟随系统皮肤**：支持原生深色标题栏与控件主题，并可实时响应 Windows 系统深浅色切换。
- **完善的配置管理**：支持在界面一键**导入配置**、**导出配置**及自定义**保存位置**，同时兼容绿色便携模式与 `%APPDATA%` 默认路径。
- **双层 Wi-Fi 检测与事件驱动**：监听系统网络接口与 WLAN 事件，切换网络即时响应；在 Windows 11 24H2+ 未开启定位权限导致 WLAN API 受限时，自动回退至 COM `INetworkListManager` 保障正常识别。
- **便捷规则配置与托盘驻留**：
  - **Wi-Fi 选择器**：调用系统主动扫描附近 Wi-Fi（展示信号强度与已保存状态），支持实时搜索、多选添加与手动输入 SSID。
  - **应用选择器**：枚举运行中进程并自动过滤系统噪声进程，显示真实程序图标，支持搜索多选、手动输入进程名或浏览 `.exe` 文件。
  - **无感后台驻留**：支持系统托盘运行、单实例防重复启动、开机自启（静默最小化到托盘）、Per-Monitor V2 高 DPI 适配。

---

## 快速开始（部署与使用）

### 方式一：直接下载运行（推荐）

1. 前往 [Releases](https://github.com/chenfeng62/wififence/releases) 页面下载最新版 `wififence.exe`。
2. 双击直接运行，无需安装，也无需管理员权限。
3. 在顶部工具栏选择守护**模式**（默认「启动程序时关闭WiFi」），并可按需切换**皮肤**（跟随系统 / 浅色 / 深色）。
4. 分别配置规则名单：
   - **左侧「监控的 Wi-Fi 列表」**：点击「扫描选择 Wi-Fi...」或直接输入 Wi-Fi 名称（SSID）。
   - **右侧双标签页应用名单**：切换「启动程序时关闭WiFi」或「开启WiFi时禁止运行」标签页，点击「运行中程序...」「浏览 .exe...」或直接输入进程名（如 `steam.exe`）。
5. 按需勾选「开机自动后台启动」与「点关闭按钮最小化到托盘」，点击「隐藏到托盘」即可在后台静默守护。

### 配置文件说明

程序使用纯文本 UTF-8 `.cfg` 配置文件，路径按以下优先级自动解析：

1. **命令行指定**：通过 `--config <路径>` 传入的自定义路径。
2. **界面自定义位置**：点击顶部「保存位置...」设置的路径（记录在注册表 `HKCU\Software\wififence\ConfigPath`）。
3. **便携模式**：`wififence.exe` 同目录下存在 `wififence.cfg` 时优先读写该文件，方便随 U 盘或文件夹整体迁移。
4. **默认模式**：以上均未设置时，自动保存至 `%APPDATA%\wififence\config.cfg`。

底部状态栏会实时显示当前生效的配置文件路径；顶部工具栏也提供**导入配置**、**导出配置**与**保存位置...**按钮，方便备份与多机迁移。

配置示例：

```ini
enabled=1
minimize_to_tray=1
mode=2
theme=0
wifi=Company_WiFi_5G
app=steam.exe
block_app=WeChat.exe
```

字段说明：
- `mode`：`0` = 启动程序时关闭WiFi，`1` = 开启WiFi时禁止运行，`2` = 同时启用两种模式。
- `theme`：`0` = 跟随系统，`1` = 浅色，`2` = 深色。
- `app=`：触发关闭 Wi-Fi 开关的应用名单；`block_app=`：受控 Wi-Fi 下直接禁止运行的应用名单。

### 命令行参数（可选）

| 参数 | 说明 |
| --- | --- |
| `--minimized` | 启动后直接隐藏到系统托盘（开启“开机自启”时默认附带此参数） |
| `--config <路径>` | 指定自定义配置文件路径 |
| `--self-test <输出路径>` | 执行系统 WLAN / WinRT Radio / 进程扫描接口自检并输出诊断报告 |
| `--mock-ssid <SSID>` | 模拟已连接到指定 Wi-Fi，用于无无线网卡环境下的功能测试 |

---

## 技术架构

本项目完全基于 Windows 原生 C 接口构建，追求零外部依赖与最小体积：

| 模块 | 实现技术 |
| --- | --- |
| **UI 与高 DPI** | Win32 API、Common Controls v6、`PerMonitorV2` DPI 感知、`SHGetFileInfoW` 提取应用图标 |
| **主题与皮肤** | 动态加载 `dwmapi.dll`（`DwmSetWindowAttribute` 原生深色标题栏）+ `uxtheme.dll`（`SetWindowTheme` 深色控件）+ 监听 `WM_SETTINGCHANGE`（`ImmersiveColorSet`）实时跟随系统 |
| **Wi-Fi 状态检测** | 动态加载 `wlanapi.dll`（零静态导入）+ `GetAdaptersAddresses` & COM `INetworkListManager` 双层回退 |
| **Wi-Fi 开关控制** | 动态加载 `combase.dll` 调用 WinRT `Windows.Devices.Radios.Radio`（纯 C vtable）+ `WlanSetInterface` 双引擎 |
| **实时事件监听** | `WlanRegisterNotification` + `iphlpapi.dll` (`NotifyIpInterfaceChange`) 事件唤醒后台监控线程 |
| **进程监控与拦截** | `CreateToolhelp32Snapshot` 扫描进程 + `OpenProcess(PROCESS_TERMINATE)` / `TerminateProcess` 实时终止禁运行进程，支持进程名与完整路径匹配 |
| **构建工具链** | MinGW-w64 GCC (`C11`) + `windres`，开启 `-Os -s -ffunction-sections -Wl,--gc-sections` 裁剪体积 |

---

## 从源码构建

### 环境要求

- Windows 10 / 11 (x64)
- MinGW-w64 GCC 工具链（推荐使用 [w64devkit](https://github.com/skeeto/w64devkit)）

### 编译步骤

1. 克隆仓库并准备 `w64devkit`（或在构建脚本中调整 `gcc` / `windres` 路径）。
2. 使用 PowerShell 执行编译脚本：

   ```powershell
   .\temp\build.ps1
   ```

   编译产物将输出至 `output\wififence.exe`，脚本同时会校验可执行文件体积与导入的 DLL（确保无第三方运行时依赖）。
3. （可选）运行自动化验证脚本（包含系统 API 自检与模拟环境下的端到端 GUI 测试）：

   ```powershell
   .\temp\verify.ps1
   ```

---

## 注意事项

- **Windows 11 24H2 及以上版本定位权限**：微软在新版系统中限制了非定位授权应用读取附近 Wi-Fi 扫描列表。若点击「扫描选择 Wi-Fi...」提示权限受限，可点击弹窗内的「开启定位权限...」前往 **设置 → 隐私和安全性 → 位置** 授权，或直接在主界面手动输入 SSID（后台连接状态检测仍可通过回退通道正常工作）。
- **拦截高权限进程**：在「开启WiFi时禁止运行」模式下，若目标程序以管理员权限运行，普通权限启动的 WiFiFence 无法将其终止（弹窗会给出相应提示）；如需拦截此类程序，请以管理员身份运行 WiFiFence。
- **无物理无线网卡环境**：台式机未安装无线网卡时，可通过 `--mock-ssid` 参数进行规则与弹窗联调测试。

---

## 开源协议

本项目采用 **MIT No-Claude (MIT-NC / MITNC-1.0)** 协议发布。

- 除被排除主体外，允许任何个人或组织自由使用、复制、修改、合并、发布、分发、再许可及销售本软件与源代码（含商业与非商业用途），只需保留原作者版权声明、许可声明及排除条款。
- **No-Claude 排除条款**：保留一切权利（含文本与数据挖掘 TDM 选择退出声明），禁止 Anthropic, PBC、其关联方、代表其行事的雇员/承包商/代理，以及其模型、产品与爬虫（如 Claude、Claude Code、ClaudeBot 等）访问、抓取、训练、微调、蒸馏、评测、基准测试或以任何形式使用本项目。

详见 [LICENSE](./LICENSE) 文件。
