# QuickPing - 局域网扫描器

一个轻量级的 Windows 局域网 IP 扫描工具，用于快速发现网段内已占用的 IP 地址和在线主机。完全使用 Windows 系统标准接口，无需管理员权限，不会被杀毒软件误报。

## 功能

- **ICMP Ping 扫描** — 使用标准 Windows ICMP API（`IcmpSendEcho`），无需管理员权限
- **多次重试检测** — 每个 IP 最多 Ping 3 次，减少因 ARP 解析或瞬时丢包造成的漏检
- **多线程并发** — 可配置线程数，快速扫描整个网段
- **图形模式** — 以彩色方块网格直观展示扫描结果（绿色=在线，红色=超时，灰色=未扫描）
- **表格模式** — 以列表形式展示 IP 地址、状态、响应时间、主机名
- **本机网段自动获取** — 启动时自动检测本机 IP 并填入网段前缀
- **主机名反向解析** — 对在线主机自动查询主机名

## 界面截图说明

```
┌─────────────────────────────────────────────┐
│ IP： [192] . [168] . [1]   范围： [1] ~ [254] │
│ 超时： [200] 毫秒   线程数： [20]              │
│ 就绪。点击 [开始] 扫描。                       │
├─────────────────────────────────────────────┤
│                                             │
│  ▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓▓       │
│  （绿色=在线  红色=超时  灰色=未扫描）         │
│                                             │
├─────────────────────────────────────────────┤
│  [ 开始 ]  [ 停止 ]       [ 表格模式 ]        │
└─────────────────────────────────────────────┘
```

## 编译

### 环境要求

- Windows 7 及以上
- Visual Studio 2015+（MSVC）或 MinGW-w64（GCC 4.9+）

### 编译命令

**MSVC**（在 Developer Command Prompt 中）：

```batch
cl /EHsc /O2 /W3 /utf-8 /MT quickping.cpp /Fe:quickping.exe /link user32.lib gdi32.lib comctl32.lib iphlpapi.lib ws2_32.lib /SUBSYSTEM:WINDOWS
```

**MinGW-w64**：

```batch
g++ -std=c++11 -municode -o quickping.exe quickping.cpp -luser32 -lgdi32 -lcomctl32 -liphlpapi -lws2_32 -latomic -static -O2 -mwindows
```

或直接运行 `build.bat` 自动检测编译器并编译。

### 编译参数说明

| 参数 | 说明 |
|------|------|
| `-std=c++11` | 启用 C++11 特性（MinGW 必需） |
| `-municode` | Unicode 入口点 `wWinMain`（MinGW） |
| `-latomic` | 链接原子操作库（MinGW GCC 4.9） |
| `-static` | 静态链接，生成独立 exe |
| `-mwindows` | GUI 子系统，无控制台窗口 |
| `/utf-8` | 按 UTF-8 解析源码，保证中文界面正常（MSVC 必需） |
| `/SUBSYSTEM:WINDOWS` | GUI 子系统，不弹出控制台窗口（MSVC 必需） |

## 使用说明

1. 启动后自动获取本机 IP 网段，也可手动修改
2. 设置扫描范围（如 1~254）、超时时间（毫秒）和线程数
3. 点击 **开始** 按钮开始扫描
4. 点击 **图形模式 / 表格模式** 切换显示方式
5. 点击 **停止** 可中断正在进行的扫描

## 技术细节

- 使用 `IcmpSendEcho`（iphlpapi.dll）进行 ICMP ping，非 raw socket，减少杀软误报
- 对每个 IP 最多重试 3 次 Ping，任意一次成功即判定为在线，降低漏检率
- 使用 `GetNameInfoW` 进行主机名反向解析
- 使用 `GetAdaptersInfo` 自动获取本机 IP 信息
- 完全使用 Win32 API，无第三方依赖，单文件即可编译

## 许可证

MIT License