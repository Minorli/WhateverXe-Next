# G83 WiFi 开机连接慢：原始证据包（2026-12-03 14:00 启动）

本文件由维护者从本机统一日志整理，供远程审查者分析。日志中 macOS 已自动把无关私有字段脱敏为 `<private>`。

## 1. 硬件与驱动

```
驱动: AirportItlwm 2.4.0 (zxystd)  UUID 753318A3-7D10-34F5-B187-FAD3AC25D69B
PHY: 802.11ac, Channel 40 (5GHz, 40MHz), Security: WPA2 Enterprise (802.1X)
接口: en1; DHCP IP 10.6.71.37/20, 网关 10.6.64.1
```

## 2. 三次启动对比（configd 统一日志）

| 启动时刻 | en1 link ACTIVE | DHCP BOUND | 关联耗时 | 拿 IP 总耗时 |
|---|---|---|---|---|
| 12-02 17:02:21 | 17:03:20 | 17:03:39 | +59s | +78s |
| 12-03 09:40:08 | 09:41:13 | 09:41:39 | +65s | +91s |
| 12-03 14:00:07 | 14:01:12 | 14:01:30 | +65s | +83s |

## 3. 本次启动的机场守护进程时间线（airportd，节选）

```
2026-12-03 14:00:15.114483+0800 0x489      Default     0x0                  236    0    airportd: (IO80211) [com.apple.WiFiManager:] AutoJoin: <airport[236]> no user logged in
2026-12-03 14:00:17.080465+0800 0x53a      Default     0x0                  236    0    airportd: (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: Setup retry intervals -->
2026-12-03 14:00:17.080624+0800 0x53a      Default     0x0                  236    0    airportd: (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: -- battery_save_mode : (
2026-12-03 14:00:17.080889+0800 0x53a      Default     0x0                  236    0    airportd: (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: -- carplay : (
2026-12-03 14:00:17.962511+0800 0x53a      Default     0x0                  236    0    airportd: (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: -- default : (
2026-12-03 14:00:17.992312+0800 0x53a      Default     0x0                  236    0    airportd: (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: -- nearby_network : (
2026-12-03 14:00:17.992498+0800 0x53a      Default     0x0                  236    0    airportd: (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: -- fg : (
2026-12-03 14:00:17.992670+0800 0x53a      Default     0x0                  236    0    airportd: (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: -- ac : (
2026-12-03 14:00:17.992820+0800 0x53a      Default     0x0                  236    0    airportd: (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: -- no_alt_interface : (
2026-12-03 14:00:17.993112+0800 0x53a      Default     0x0                  236    0    airportd: (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: -- inactive : (
2026-12-03 14:00:17.993219+0800 0x53a      Default     0x0                  236    0    airportd: (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: -- assoc : (
2026-12-03 14:00:17.993242+0800 0x53a      Default     0x0                  236    0    airportd: (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: -- companion_mode : (
2026-12-03 14:00:17.993284+0800 0x53a      Default     0x0                  236    0    airportd: (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: -- hotspot : (
2026-12-03 14:00:18.001096+0800 0x78f      Default     0x0                  236    0    airportd: (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: Updated retry schedule (none 
2026-12-03 14:00:18.002148+0800 0x78f      Default     0xb57                236    0    airportd: (CoreWiFi) [com.apple.WiFiManager:] [corewifi] END REQ [SCAN CACHE UPDATED EVENT] took 
2026-12-03 14:00:18.003557+0800 0x78f      Default     0xb57                236    0    airportd: (CoreWiFi) [com.apple.WiFiManager:] [corewifi] BEGIN REQ [AUTO-JOIN STATUS CHANGED EVEN
2026-12-03 14:00:18.003688+0800 0x75a      Default     0xb57                236    0    airportd: (CoreWiFi) [com.apple.WiFiManager:] [corewifi] END REQ [AUTO-JOIN STATUS CHANGED EVENT]
2026-12-03 14:00:18.005047+0800 0x53a      Default     0x0                  236    0    airportd: (IO80211) [com.apple.WiFiManager:] AutoJoin: <airport[236]> -[CWXPCSubsystem updateAuto
2026-12-03 14:00:18.020958+0800 0x78f      Default     0x0                  236    0    airportd: (IO80211) [com.apple.WiFiManager:] AutoJoin: <airport[236]> no user logged in
2026-12-03 14:00:18.021161+0800 0x768      Default     0x0                  236    0    airportd: (IO80211) [com.apple.WiFiManager:] AutoJoin: <airport[236]> no user logged in
2026-12-03 14:00:18.165130+0800 0x4a2      Default     0x0                  236    0    airportd: (CoreWiFi) [com.apple.WiFiManager:] [corewifi] BEGIN REQ [AUTO-JOIN STATUS CHANGED EVEN
2026-12-03 14:00:18.165340+0800 0x53a      Default     0x0                  236    0    airportd: (CoreWiFi) [com.apple.WiFiManager:] [corewifi] END REQ [AUTO-JOIN STATUS CHANGED EVENT]
2026-12-03 14:00:18.274967+0800 0x76b      Default     0x0                  236    0    airportd: (IO80211) [com.apple.WiFiManager:] AutoJoin: <airport[236]> BACKGROUND SCAN SCHEDULED o
2026-12-03 14:00:18.277382+0800 0x78f      Default     0x0                  236    0    airportd: (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: Updated configured known netw
2026-12-03 14:00:18.278226+0800 0x76b      Default     0x0                  236    0    airportd: (IO80211) [com.apple.WiFiManager:] AutoJoin: <airport[236]> -[CWXPCInterfaceContext cle
2026-12-03 14:00:18.278241+0800 0x76b      Default     0x0                  236    0    airportd: (IO80211) [com.apple.WiFiManager:] AutoJoin: <airport[236]> -[CWXPCInterfaceContext cle
2026-12-03 14:00:18.278371+0800 0x78f      Default     0x0                  236    0    airportd: (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: Resetting retry interval inde
2026-12-03 14:00:18.278585+0800 0x75a      Default     0x0                  236    0    airportd: (IO80211) [com.apple.WiFiManager:] Scan: <airport[236]> Perform scan for pid 150 (locat
2026-12-03 14:00:18.279450+0800 0x53a      Default     0x0                  236    0    airportd: (IO80211) [com.apple.WiFiManager:] Scan: <airport[236]> -[CWXPCConnection __performScan
2026-12-03 14:00:18.279572+0800 0x53a      Default     0x0                  236    0    airportd: (IO80211) [com.apple.WiFiManager:] Scan: <airport[236]> Scan request for locationd will
2026-12-03 14:00:18.279608+0800 0x53a      Default     0x0                  236    0    airportd: (IO80211) [com.apple.WiFiManager:] Scan: <airport[236]> -[CWXPCSubsystem performScanWit
2026-12-03 14:00:18.281917+0800 0x53a      Default     0x0                  236    0    airportd: (IO80211) [com.apple.WiFiManager:] Scan: <airport[236]> -[CWXPCSubsystem performScanWit
2026-12-03 14:00:18.284846+0800 0x78f      Default     0x0                  236    0    airportd: (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: Updated supported channels
2026-12-03 14:00:18.284849+0800 0x78f      Default     0x0                  236    0    airportd: (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: Resetting retry interval inde
2026-12-03 14:00:18.285245+0800 0x53a      Error       0x0                  236    0    airportd: (IO80211) Apple80211Scan:1489 @[13.037885] ifname['en1'], total time [0.000692], err[-5
2026-12-03 14:00:18.285302+0800 0x53a      Default     0x0                  236    0    airportd: (IO80211) [com.apple.WiFiManager:] Scan: <airport[236]> -[CWXPCSubsystem performScanWit
2026-12-03 14:00:18.285365+0800 0x53a      Default     0x0                  236    0    airportd: (IO80211) [com.apple.WiFiManager:] Scan: <airport[236]> -[CWXPCConnection __performScan
2026-12-03 14:00:18.285523+0800 0x758      Default     0x0                  236    0    airportd: (IO80211) [com.apple.WiFiManager:] AutoJoin: <airport[236]> Failed cache-assisted scan 
2026-12-03 14:00:18.285601+0800 0x758      Default     0x0                  236    0    airportd: (IO80211) [com.apple.WiFiManager:] Scan: <airport[236]> Completed scan for pid 150 (loc
2026-12-03 14:00:18.286559+0800 0x78f      Default     0x0                  236    0    airportd: (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: Auto-join triggered (uuid=441
```

## 4. 扫描参数（CoreWiFi 自动加入调度转储）

```
    "interval=900, count=18446744073709551615, BSSChannelsOnly=0, maxBSSChannelAge=2592000, maxBSSChannelCount=3, passiveScan=1, dwellTime=110, autoHotspotFallback=0, includeAdjacent5GH
    "interval=0, count=2, BSSChannelsOnly=1, maxBSSChannelAge=0, maxBSSChannelCount=3, passiveScan=0, dwellTime=40, autoHotspotFallback=0, includeAdjacent5GHzChannel=0, alwaysIncludeRem
    "interval=0, count=2, BSSChannelsOnly=1, maxBSSChannelAge=0, maxBSSChannelCount=3, passiveScan=0, dwellTime=40, autoHotspotFallback=0, includeAdjacent5GHzChannel=1, alwaysIncludeRem
    "interval=0, count=1, BSSChannelsOnly=0, maxBSSChannelAge=0, maxBSSChannelCount=3, passiveScan=0, dwellTime=40, autoHotspotFallback=0, includeAdjacent5GHzChannel=0, alwaysIncludeRem
    "interval=0, count=2, BSSChannelsOnly=1, maxBSSChannelAge=0, maxBSSChannelCount=3, passiveScan=0, dwellTime=40, autoHotspotFallback=0, includeAdjacent5GHzChannel=0, alwaysIncludeRem
    "interval=0, count=2, BSSChannelsOnly=1, maxBSSChannelAge=0, maxBSSChannelCount=3, passiveScan=0, dwellTime=40, autoHotspotFallback=0, includeAdjacent5GHzChannel=1, alwaysIncludeRem
    "interval=0, count=1, BSSChannelsOnly=0, maxBSSChannelAge=0, maxBSSChannelCount=3, passiveScan=0, dwellTime=40, autoHotspotFallback=0, includeAdjacent5GHzChannel=0, alwaysIncludeRem
    "interval=0, count=2, BSSChannelsOnly=1, maxBSSChannelAge=0, maxBSSChannelCount=3, passiveScan=0, dwellTime=40, autoHotspotFallback=0, includeAdjacent5GHzChannel=0, alwaysIncludeRem
    "interval=0, count=2, BSSChannelsOnly=1, maxBSSChannelAge=0, maxBSSChannelCount=3, passiveScan=0, dwellTime=40, autoHotspotFallback=0, includeAdjacent5GHzChannel=1, alwaysIncludeRem
    "interval=0, count=1, BSSChannelsOnly=0, maxBSSChannelAge=0, maxBSSChannelCount=3, passiveScan=0, dwellTime=40, autoHotspotFallback=0, includeAdjacent5GHzChannel=0, alwaysIncludeRem
```

## 5. DHCP 阶段完整序列（configd）

```
2026-12-03 14:00:14.855643+0800 0x474      Default     0x0                  113    0    configd: (IPConfiguration) [com.apple.IPConfiguratio
2026-12-03 14:00:14.857706+0800 0x474      Default     0x0                  113    0    configd: (IPConfiguration) [com.apple.IPConfiguratio
2026-12-03 14:00:14.962913+0800 0x436      Default     0x0                  113    0    configd: (IPConfiguration) [com.apple.IPConfiguratio
2026-12-03 14:00:14.962914+0800 0x436      Default     0x0                  113    0    configd: (IPConfiguration) [com.apple.IPConfiguratio
2026-12-03 14:01:12.253497+0800 0x131f     Default     0x0                  113    0    configd: (IPConfiguration) [com.apple.IPConfiguratio
2026-12-03 14:01:12.256854+0800 0x131f     Default     0x0                  113    0    configd: (IPConfiguration) [com.apple.IPConfiguratio
2026-12-03 14:01:12.257060+0800 0x131f     Default     0x0                  113    0    configd: (IPConfiguration) [com.apple.IPConfiguratio
2026-12-03 14:01:12.257434+0800 0x131f     Default     0x0                  113    0    configd: (IPConfiguration) [com.apple.IPConfiguratio
2026-12-03 14:01:12.257466+0800 0x131f     Default     0x0                  113    0    configd: (IPConfiguration) [com.apple.IPConfiguratio
2026-12-03 14:01:12.258472+0800 0x131f     Default     0x0                  113    0    configd: (IPConfiguration) [com.apple.IPConfiguratio
2026-12-03 14:01:14.253504+0800 0xbe1      Default     0x0                  113    0    configd: (IPConfiguration) [com.apple.IPConfiguratio
2026-12-03 14:01:16.493112+0800 0x131f     Default     0x0                  113    0    configd: (IPConfiguration) [com.apple.IPConfiguratio
2026-12-03 14:01:21.323580+0800 0x131f     Default     0x0                  113    0    configd: (IPConfiguration) [com.apple.IPConfiguratio
2026-12-03 14:01:29.414358+0800 0x131f     Default     0x0                  113    0    configd: (IPConfiguration) [com.apple.IPConfiguratio
2026-12-03 14:01:29.432872+0800 0x131f     Default     0x0                  113    0    configd: (IPConfiguration) [com.apple.IPConfiguratio
2026-12-03 14:01:30.437563+0800 0xbe2      Default     0x0                  113    0    configd: (IPConfiguration) [com.apple.IPConfiguratio
2026-12-03 14:01:30.437591+0800 0xbe2      Default     0x0                  113    0    configd: (IPConfiguration) [com.apple.IPConfiguratio
2026-12-03 14:01:30.437882+0800 0xbe2      Default     0x0                  113    0    configd: (IPConfiguration) [com.apple.IPConfiguratio
2026-12-03 14:01:30.487275+0800 0xbe2      Default     0x0                  113    0    configd: (IPConfiguration) [com.apple.IPConfiguratio
2026-12-03 14:01:32.105914+0800 0x131e     Default     0x0                  113    0    configd: (IPConfiguration) [com.apple.IPConfiguratio
2026-12-03 14:01:32.113439+0800 0xe0c      Default     0x0                  113    0    configd: (IPConfiguration) [com.apple.IPConfiguratio
```

## 6. 观察与待审查问题

- 单次 SCAN 请求耗时 **8.94 秒**（CoreWiFi END REQ [SCAN]）；扫描参数含 `passiveScan=1`、`dwellTime=110`、多轮 BSSChannelsOnly 扫描。
- 关联完成后 DHCP 经历 4–6 次 INIT 重试（约 18–20 秒）才 BOUND。
- 企业网 802.1X：关联后 airportd 有 SecTrust/SecKeyVerify 活动（证书评估）。
- 问：~65 秒关联时间的构成（固件加载/扫描/802.1X 认证各占多少）？哪些在 itlwm 驱动侧可优化、哪些在系统策略侧？
- 问：DHCP 多次 INIT 是否与 IPv6 RA/交换机行为相关？
- 问：上游 itlwm 是否有已知的开机慢关联问题与修复？
