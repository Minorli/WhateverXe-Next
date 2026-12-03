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
14:00:15.114 (IO80211) [com.apple.WiFiManager:] AutoJoin: <airport[236]> no user logged in
14:00:17.080 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: Setup retry intervals -->
14:00:17.080 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: -- battery_save_mode : (
14:00:17.080 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: -- carplay : (
14:00:17.962 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: -- default : (
14:00:17.992 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: -- nearby_network : (
14:00:17.992 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: -- fg : (
14:00:17.992 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: -- ac : (
14:00:17.992 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: -- no_alt_interface : (
14:00:17.993 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: -- inactive : (
14:00:17.993 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: -- assoc : (
14:00:17.993 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: -- companion_mode : (
14:00:17.993 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: -- hotspot : (
14:00:18.001 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: Updated retry schedule (none --> ac)
14:00:18.003 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] BEGIN REQ [AUTO-JOIN STATUS CHANGED EVENT] (pid=150 proc=locationd bundleID=com.apple.locationd codesignID=com.apple.locationd service=com.apple.corewlan-xpc qos=21 intf=(null) uuid=CDF0B info=<redacted>)
14:00:18.003 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] END REQ [AUTO-JOIN STATUS CHANGED EVENT] took 0.000123519s (pid=150 proc=locationd bundleID=com.apple.locationd codesignID=com.apple.locationd service=com.apple.corewlan-xpc qos=21 intf=(null) uuid=CDF0B err=0 reply=(null)
14:00:18.005 (IO80211) [com.apple.WiFiManager:] AutoJoin: <airport[236]> -[CWXPCSubsystem updateAutoJoinDisableState]_block_invoke: AutoJoin ENABLED (assert=no, activity=no, join=no, until=(null), prev=DISABLED)
14:00:18.274 (IO80211) [com.apple.WiFiManager:] AutoJoin: <airport[236]> BACKGROUND SCAN SCHEDULED on interface en1 in 60.0s with SSID list <redacted>, remaining SSID list <redacted>
14:00:18.277 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: Updated configured known networks
14:00:18.278 (IO80211) [com.apple.WiFiManager:] AutoJoin: <airport[236]> -[CWXPCInterfaceContext clearAllProblematicNetworks]_block_invoke: Unblacklisting all networks.
14:00:18.278 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: Resetting retry interval index (schedule=ac)
14:00:18.284 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: Updated supported channels
14:00:18.285 (IO80211) [com.apple.WiFiManager:] AutoJoin: <airport[236]> Failed cache-assisted scan request for locationd with channels {(
14:00:18.286 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: Auto-join triggered (uuid=44127, addedAt=(null), params=trigger=aj_enabled, mode=default, preferredChannels=((null)), target=((null)), autoHotspot=0, throttled=0)
14:00:18.287 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: Will run request (qos=25, request=uuid=44127, addedAt=2026-12-03 14:00:18.287 +0800, params=trigger=aj_enabled, mode=default, preferredChannels=((null)), target=((null)), autoHotspot=0, throttled=0
14:00:18.304 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: Auto-join STARTED (uuid=44127, addedAt=2026-12-03 14:00:18.287 +0800, params=trigger=aj_enabled, mode=default, preferredChannels=((null)), target=((null)), autoHotspot=0, throttled=0)
14:00:18.305 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: Will NOT include supported 6GHz channels
14:00:18.305 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: Known Networks (59)
14:00:18.306 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: -- <redacted> - ssid=<redacted> (318654045), security=wpa3-transition, privateMAC=[(null) ((null))], captive=[state=no, login=(null)], bbh=[(null) ((null))], assoc=2025-02-06 02:50:05.938 +0800 (user), addedAt=[2025-02-06 02:50:05.940 +0800 (reason=Cloud Sync, vers=(null))]
14:00:18.310 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: Nearby Recommended Networks (0)
14:00:18.310 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: Known network '<redacted>' is not allowed (error=(1 'Known network profile unused for 72 weeks'), network=(<redacted> - ssid=<redacted> (318654045), security=wpa3-transition, privateMAC=[(null) ((null))], captive=[state=no, login=(null)], bbh=[(null) ((null))], assoc=2025-02-06 02:50:05.938 +0800 (user), addedAt=[2025-02-06 02:50:05.940 +0800 (reason=Cloud Sync, vers=(null))]))
14:00:18.314 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: Auto-join triggered (uuid=D4FEC, addedAt=(null), params=trigger=power_on, mode=default, preferredChannels=((null)), target=((null)), autoHotspot=0, throttled=0)
14:00:18.314 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: Queueing block for new auto-join trigger with higher QoS (qos=33, prev=0, trigger=power_on)
14:00:18.323 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: All known networks are non-Passpoint, will not deprioritize SSID-based matching for Passpoint networks
14:00:18.323 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: Auto-join NON-DEFERRED NETWORKS (12)
14:00:18.324 (CoreWiFi) [com.apple.WiFiManager:] [corewifi] AUTO-JOIN: Hidden SSIDs (0) : (null)
```

## 4. 扫描参数（CoreWiFi 自动加入调度转储）

```
    "interval=900, count=18446744073709551615, BSSChannelsOnly=0, maxBSSChannelAge=2592000, maxBSSChannelCount=3, passiveScan=1, dwellTime=110, autoHotspotFallback=0, includeAdjacent5GHzChannel=0, alwaysIncludeRemainingNon2GHzChannels=0, includeOnlyRemaining5GHzChannels=0, alwaysInclude6GHzPSCChannels=0"
    "interval=0, count=2, BSSChannelsOnly=1, maxBSSChannelAge=0, maxBSSChannelCount=3, passiveScan=0, dwellTime=40, autoHotspotFallback=0, includeAdjacent5GHzChannel=0, alwaysIncludeRemainingNon2GHzChannels=0, includeOnlyRemaining5GHzChannels=0, alwaysInclude6GHzPSCChannels=0",
    "interval=0, count=2, BSSChannelsOnly=1, maxBSSChannelAge=0, maxBSSChannelCount=3, passiveScan=0, dwellTime=40, autoHotspotFallback=0, includeAdjacent5GHzChannel=1, alwaysIncludeRemainingNon2GHzChannels=0, includeOnlyRemaining5GHzChannels=0, alwaysInclude6GHzPSCChannels=0",
    "interval=0, count=1, BSSChannelsOnly=0, maxBSSChannelAge=0, maxBSSChannelCount=3, passiveScan=0, dwellTime=40, autoHotspotFallback=0, includeAdjacent5GHzChannel=0, alwaysIncludeRemainingNon2GHzChannels=0, includeOnlyRemaining5GHzChannels=1, alwaysInclude6GHzPSCChannels=0",
    "interval=0, count=2, BSSChannelsOnly=1, maxBSSChannelAge=0, maxBSSChannelCount=3, passiveScan=0, dwellTime=40, autoHotspotFallback=0, includeAdjacent5GHzChannel=0, alwaysIncludeRemainingNon2GHzChannels=0, includeOnlyRemaining5GHzChannels=0, alwaysInclude6GHzPSCChannels=0",
    "interval=0, count=2, BSSChannelsOnly=1, maxBSSChannelAge=0, maxBSSChannelCount=3, passiveScan=0, dwellTime=40, autoHotspotFallback=0, includeAdjacent5GHzChannel=1, alwaysIncludeRemainingNon2GHzChannels=0, includeOnlyRemaining5GHzChannels=0, alwaysInclude6GHzPSCChannels=0",
    "interval=0, count=1, BSSChannelsOnly=0, maxBSSChannelAge=0, maxBSSChannelCount=3, passiveScan=0, dwellTime=40, autoHotspotFallback=0, includeAdjacent5GHzChannel=0, alwaysIncludeRemainingNon2GHzChannels=0, includeOnlyRemaining5GHzChannels=1, alwaysInclude6GHzPSCChannels=0",
    "interval=0, count=2, BSSChannelsOnly=1, maxBSSChannelAge=0, maxBSSChannelCount=3, passiveScan=0, dwellTime=40, autoHotspotFallback=0, includeAdjacent5GHzChannel=0, alwaysIncludeRemainingNon2GHzChannels=0, includeOnlyRemaining5GHzChannels=0, alwaysInclude6GHzPSCChannels=0",
    "interval=0, count=2, BSSChannelsOnly=1, maxBSSChannelAge=0, maxBSSChannelCount=3, passiveScan=0, dwellTime=40, autoHotspotFallback=0, includeAdjacent5GHzChannel=1, alwaysIncludeRemainingNon2GHzChannels=0, includeOnlyRemaining5GHzChannels=0, alwaysInclude6GHzPSCChannels=0",
    "interval=0, count=1, BSSChannelsOnly=0, maxBSSChannelAge=0, maxBSSChannelCount=3, passiveScan=0, dwellTime=40, autoHotspotFallback=0, includeAdjacent5GHzChannel=0, alwaysIncludeRemainingNon2GHzChannels=0, includeOnlyRemaining5GHzChannels=1, alwaysInclude6GHzPSCChannels=0",
```

## 5. DHCP 阶段完整序列（configd）

```
14:00:14.855 (IPConfiguration) [com.apple.IPConfiguration:Server] DHCP en1: start
14:00:14.857 (IPConfiguration) [com.apple.IPConfiguration:Server] en1 link INACTIVE
14:00:14.962 (IPConfiguration) [com.apple.IPConfiguration:Server] DHCP en1: status = 'media inactive'
14:00:14.962 (IPConfiguration) [com.apple.IPConfiguration:Server] DHCP en1: INACTIVE
14:01:12.253 (IPConfiguration) [com.apple.IPConfiguration:Server] en1 link ACTIVE [link address changed]
14:01:12.256 (IPConfiguration) [com.apple.IPConfiguration:Server] DHCP en1: status = 'media inactive'
14:01:12.257 (IPConfiguration) [com.apple.IPConfiguration:Server] DHCP en1: INACTIVE
14:01:12.257 (IPConfiguration) [com.apple.IPConfiguration:Server] DHCP en1: INIT
14:01:12.257 (IPConfiguration) [com.apple.IPConfiguration:Server] DHCP en1: not supplying hostname
14:01:12.258 (IPConfiguration) [com.apple.IPConfiguration:Server] DHCP en1: INIT waiting at 0 for 1.991649
14:01:14.253 (IPConfiguration) [com.apple.IPConfiguration:Server] DHCP en1: INIT waiting at 1.99568 for 2.232968
14:01:16.493 (IPConfiguration) [com.apple.IPConfiguration:Server] DHCP en1: INIT waiting at 4.23486 for 4.826543
14:01:21.323 (IPConfiguration) [com.apple.IPConfiguration:Server] DHCP en1: INIT waiting at 9.06592 for 8.087744
14:01:29.414 (IPConfiguration) [com.apple.IPConfiguration:Server] DHCP en1: INIT waiting at 17.1567 for 8.088472
14:01:29.432 (IPConfiguration) [com.apple.IPConfiguration:Server] DHCP en1: INIT gathering began at 17.1754
14:01:30.437 (IPConfiguration) [com.apple.IPConfiguration:Server] DHCP en1: SELECT
14:01:30.437 (IPConfiguration) [com.apple.IPConfiguration:Server] DHCP en1: not supplying hostname
14:01:30.437 (IPConfiguration) [com.apple.IPConfiguration:Server] DHCP en1: SELECT waiting at 18.1801 for 1.000000
14:01:30.487 (IPConfiguration) [com.apple.IPConfiguration:Server] DHCP en1: BOUND
14:01:32.105 (IPConfiguration) [com.apple.IPConfiguration:Server] DHCP en1: setting 10.6.71.37 netmask 255.255.240.0 broadcast 10.6.79.255
14:01:32.113 (IPConfiguration) [com.apple.IPConfiguration:Server] DHCP en1: publish success { IPv4, DNS, DHCP }
```

## 6. 观察与待审查问题

- 单次 SCAN 请求耗时 **8.94 秒**（CoreWiFi END REQ [SCAN]）；扫描参数含 `passiveScan=1`、`dwellTime=110`、多轮 BSSChannelsOnly 扫描。
- 关联完成后 DHCP 经历 4–6 次 INIT 重试（约 18–20 秒）才 BOUND。
- 企业网 802.1X：关联后 airportd 有 SecTrust/SecKeyVerify 活动（证书评估）。
- 问：~65 秒关联时间的构成（固件加载/扫描/802.1X 认证各占多少）？哪些在 itlwm 驱动侧可优化、哪些在系统策略侧？
- 问：DHCP 多次 INIT 是否与 IPv6 RA/交换机行为相关？
- 问：上游 itlwm 是否有已知的开机慢关联问题与修复？

## 7. 维护者补采结果（按 §13.1 命令，针对 14:00:07 启动）

```text
# 4 次自动加入的信道限定扫描全部立即失败（14:00:18.33–18.37）：
14:00:18.337 AutoJoin: Failed auto-join scan request with channels {( ... )}
14:00:18.347 AutoJoin: Failed auto-join scan request with channels {( ... )}
14:00:18.367 AutoJoin: Failed auto-join scan request with channels {( ... )}
14:00:18.375 AutoJoin: Failed auto-join scan request with channels {( ... )}

# 802.1X 控制接口不可用：
14:00:14.194 configd: dlsym cannot find symbol stop in EAPOLController.bundle
14:00:14.194 configd: dlsym cannot find symbol stop_EAPOLController
14:00:17.011 airportd: CWFEAP8021X not found with ...
14:00:26.047 airportd: CWEAPOLClient eapolClientControlMode: failed to retrieve 8021X state (2)
14:00:32.752 airportd: CWEAPOLClient eapolClientControlMode: failed to retrieve 8021X state (2)

# 登录状态：
14:00:14.425 loginwindow: login state: InitialState
14:00:24.321 loginwindow: login state: WindowServer...（此后 airportd 日志不再出现 no user logged in）
14:01:12.253 configd: en1 link ACTIVE

# 窗口内唯一完成的 SCAN 请求在 link ACTIVE 之后：
14:01:41.262 END REQ [SCAN] took 8.937551863s

# 802.1X 配置描述文件：profiles show -type configuration 无 802/EAP 输出（未装描述文件）
```

**维护者解读（供审查者确认）**：
- H1 得到强支持：自动加入的信道限定扫描请求**全部失败**（驱动不支持该 API），窗口内没有为关联服务的成功扫描；
- HD1/H3：`CWFEAP8021X not found` + EAPOLController 符号加载失败——airportd 的 802.1X 控制通道不可用，
  链路状态很可能由驱动自身报告；EAP 由驱动内部完成或在 link up 后才进行；
- 关联阶段的 54 秒里，airportd 可见的只有失败重试，成功路径在驱动内部，**需要 itlwm 侧日志级别**
  （该驱动不写统一日志）才能进一步分解——驱动侧修改的前提已具备（H1 明确）。
