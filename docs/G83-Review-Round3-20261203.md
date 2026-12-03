# G83 第三轮审查任务清单（2026-12-03 晚）

前两轮审查（PR #1、#2）的修复已合入 `main` 并在实机验证。本文档列出第三轮需要审查/修复的问题，
按优先级排序，并附可复现的数据摘要（原始证据只在维护者本机）。

## 0. 第二轮修复的实机验证结果（供审查者确认闭环）

| 项 | 结果 |
|---|---|
| `TGLOrphanObserveReady` | **Yes**（UUID `59BFDDAE` 构建，14:00:07 启动）——`SiteCalls/verifySite` 的 E8/位移/立即数校验在真实 16.0.32 二进制上安装成功（审查清单的第一项硬件证据） |
| 站点字节校验 | 本机二进制实测三站点 PASS（0x6956F/0x56AD/0x2F25F，位移目标均为 0x15E90） |
| hwctx 偏移 | GL +0x1298、CL +0x1128、Queue 函数体内 +0x6A8/+0x6B0，逐一在二进制中确认 |
| 构建非可复现 | 两次同源构建 UUID/SHA 不同（LC_UUID/签名噪声）——已把指纹语义改为"标识部署二进制"，见 `efi-manifest.json` 的 note |

## 1. WiFi 开机连接慢（新，最高优先）

**现象**（用户报告）：开机后 WiFi 可用很慢。

**数据**（统一日志，三次启动一致，非回归）：

| 启动时刻 | en1 link ACTIVE（关联完成） | DHCP BOUND（拿到 IP） |
|---|---|---|
| 12-02 17:02:21 | 17:03:20（+59s） | 17:03:39（+78s） |
| 12-03 09:40:08 | 09:41:13（+65s） | 09:41:39（+91s） |
| 12-03 14:00:07 | 14:01:12（+65s） | 14:01:30（+83s） |

- 驱动：AirportItlwm 2.4.0（zxystd）；PHY 802.11ac，信道 40（5GHz，40MHz）；
  **安全类型 WPA2 Enterprise（802.1X）**；关联后 `authd` 参与 EAP 认证。
- DHCP 阶段另有 4–6 次 INIT 重试（约 18–20 秒）。

**请审查**：
1. 关联 ~65 秒的构成：itlwm 的固件加载/扫描（passiveScan=1、dwellTime=110ms、多轮扫描）与
   802.1X EAP 认证各占多少？哪些是可优化的（驱动侧 vs 系统策略侧）？
2. DHCP 多次 INIT 是否与 IPv6 RA/企业网交换机行为有关？有无安全缓解（非禁用服务）？
3. 上游有没有已知的 itlwm 开机慢关联问题与修复（版本/参数层面）？

**原始证据**：`docs/g83-wifi-boot-evidence-20261203.md`（维护者整理的本机日志节选：airportd 时间线、扫描参数、慢请求、DHCP 完整序列；日志内 `<private>` 为 macOS 自动脱敏）。

**边界**：WiFi 与 WEX 无关（不同驱动）；不要为此改动任何 GPU 相关代码。

## 2. B 类风暴规则的实机裁决（延续上一轮结论）

审查者立场（维持）：B 类规则无法从现有证据证明可上线。维护者已部署 v10.5+ 作**受控实机验证**，
预期信号：
- 风暴中出现 `completions>0`、`lastReason==0`；
- 风暴数秒收敛（对比历史 11 分钟/79 次）；
- **被完成的戳之后没有被再次执行**（若被再次执行 → 立即 `-wex-no-orphan-storm` 关闭 B 类）。
请审查者在收到实机观测数据后裁决：继续、加守卫（§12.5 方向）或下线。

## 3. C 类拆除豁免的残余风险（延续）

`RING_HEAD/TAIL` 只覆盖"将死上下文装在本引擎且环已取空"；pending 端口、本引擎他上下文、
后写 PIPE_CONTROL 不在覆盖范围（§12.x 已按 R3 精确表述）。请评估是否有低成本判据可加强；
无则维持"接受并观察"。

## 4. 跨引擎（BCS）善后（未解决）

风暴中 BCS 常出现 `IPEHR=0x0e009002`（GTE 信号量等待），其生产者是被复位销毁的 RCS 工作；
原生 `processGPUReset` 只清被归责引擎（#163 侧发现）。是否应移植 #109 gpurec 的兄弟引擎
复位/HWS_PGA 重建？请给出风险评估与最小方案。

## 5. 恢复完成戳的等待超时（未处理）

12-01 12:01 风暴出现过一次 `TimedOut`（target 0xcc54 / observed 0xcc4a）。设计禁止在恢复锁内
重试。是否有安全的替代（例如在锁外调度一次补发）？请评估。

## 6. DEBUG 构建栈预算（预存在）

`processTGLAccelerator` 栈帧 6364 B > 6144 B 预算，DEBUG 构建失败。是否值得拆函数解决，
以便未来能跑 DEBUG 构建？

## 7. 禁用试验补丁的评估（新）

`tglTahoeDisabledTrials=31` 关闭五项：completion const alternative / INDIRECT_CTX 失效
（Wa_18022495364）/ same-tail / GSYNC / RPCS 全 slice。我们的初始挂起与
"state-cache invalidate + FLUSH_L3" 相关（§4），其中前两项与该家族直接相关。请评估：
在 B/C 规则验证之后，是否有依据逐个试验？每项的预期收益与回归风险？

## 8. 其他（低优先，可选）

- SyncFlip 路由（1.0.5，`Loaded` 标志）仍未路由（Routed=No），已搁置；有想法可提。
- 外接屏唤醒 ~7 秒：已确认为 Apple 显示策略轮次节奏（驱动调用 <0.21s），无 WEX 修复面。

## 交付要求

- 分支 `review/g83-round3-20261203` + PR；仅改仓库内容，不接触真机；
- 每个修复独立小提交，标注验证级别（CPU/模拟 vs 需实机）；不得把未实机验证写为"已修复"；
- WiFi 部分若无法在代码层解决，给出可执行的分析结论与建议（哪一层、哪一侧）即可，不必强行改代码；
- 文档：`docs/G83-Storm-Investigation-20261203.md` 追加 §13 记录本轮结论。

## 14. WiFi 本地方案落地（2026-12-03 下午）——驱动侧补丁 + 系统级 profile

### 14.1 根因链（最终版）

1. **802.1X 凭据是用户级钥匙串条目**（`com.apple.network.eap.user.item.wlan.ssid.ASPire-WiFi`，
   登录钥匙串，登录前不可用）→ EAP 必须等用户登录；
2. **系统 EAPOL 通道在 Tahoe 下不工作**（`CWFEAP8021X not found`，`eapolClientControlMode`
   状态失败）→ 登录前无法由系统完成认证；已安装 System 作用域 802.1X profile 后，
   EAP 仍由用户会话内的客户端发起；
3. **驱动的扫描门控**：`setSCAN_REQ/setSCAN_REQ_MULTIPLE` 在 `ic_state <= S_INIT` 时返回
   EINVAL → 开机自动加入的信道扫描全部立即失败（实测 4 次/启动），关联只能等驱动内部
   发现（~54 秒窗口）；
4. DHCP 在 link ACTIVE 后立即开始，而 EAP 完成前端口未授权 → DISCOVER 被丢弃并重试
   （HD1；重试链长度与 EAP 完成时刻相关）。

### 14.2 已落地的修改

- **驱动补丁（本地构建、已部署）**：`AirportItlwmSkywalkInterface.cpp` 与
  `AirportSTAIOCTL.cpp` 三处移除 `state <= S_INIT` 的 EINVAL 门控（请求只触发假完成
  定时器，状态门控无保护价值）。构建走与现装包相同的 CI 管线：
  `Minorli/itlwm`（fork 自 `wfx1024/itlwm`）分支 `g83/wifi-latency`，工作流
  [run 47056663529](https://github.com/Minorli/itlwm/actions/runs/47056663529) 全绿；
  部署 UUID `EF16ACCC-3243-3300-95B6-2CBEFA92C19E`（版本 2.4.0）。
- **回退点**：未打补丁的基线构建（UUID `753318A3`，与现装原版逐位一致）保存在
  维护者私有目录 `g83-machine-local/AirportItlwm-rollback-4240f66/`，不占 EFI 分区
  （AirportItlwm kext 15.9 MB 超过 EFI 余量，故不进 ESP 备份）。
- **系统级 802.1X profile**（PEAP/MSCHAPv2，System 作用域）已安装；首次信任已存在。

### 14.3 测量结果

| 指标 | 基线（14:58 启动） | 补丁后（15:24 启动） |
|---|---|---|
| 自动加入扫描失败 | 4 次（EINVAL） | **0 次** |
| 接口就绪 → link ACTIVE | 52 s | **45 s** |
| link ACTIVE → DHCP BOUND | 3 s | 18 s（EAP 对齐重试） |
| 开机 → 拿到 IP | 64 s | 70 s（登录速度方差主导） |

### 14.4 边界与后续

- 登录前自动连接需要修复系统 EAPOL 通道（`configd`/EAPOLController 在 Tahoe 实机上的
  版本/权限问题），超出驱动范围；驱动侧收益（扫描失败消除、关联提前 ~7-9 s）已取得。
- 补丁作为上游贡献候选保留在 `Minorli/itlwm:g83/wifi-latency`（CI 可复现）。
- 通道列表/SSID 窄扫描的进一步优化未做（请求参数目前被忽略），收益预计有限。
