# G83（Tiger Lake 9A49）GPU 挂起与恢复路径调查记录（2026-11-24 → 2026-12-03）

本文档汇总本机（Tiger Lake-LP，Iris Xe 9A49 rev01，Dynabook G83 平台）在 2026-11-24 至 12-03
期间出现的 GPU 挂起、复位风暴与整机死机现象，分析过程、证据链、修复迭代与当前状态。
面向外部审查：结论均标注证据等级；原始采集数据保留在维护者本机，不随仓库发布。

## 1. 摘要

- 故障分三类：
  - **A. CSB intake 致命**：驱动对未识别的上下文状态缓冲事件主动 panic，表现为瞬时冻结
    （打开 Photos 即死机）。已在 v7/v8 修复并经受控复现验证。
  - **B. RCS 计算挂起 → 复位风暴**：mediaanalysisd/PhotoAnalysis 的 Metal 计算在 RCS 上挂死；
    内核复位循环不收敛，长时间持有加速器全局锁，最终触发 WindowServer 用户态看门狗 panic。
  - **C. 拆除活锁**：客户端拆除线程在 `eventTimeout → checkForProgress` 等待中永不返回，
    同样持锁导致全机卡死（stackspin 首次捕获于 2026-12-02 16:47）。
- 初始计算挂起本身（B 的触发）位于硬件/编译器层，社区（上游 #163/#200/#239）与本机分析一致认为
  无法在驱动内根修；修复策略为**把不可收敛的恢复循环变成有界、可自愈的完成规则**（v10.x），
  使局部 GPU 挂起不再升级为整机死机。
- 当前状态：v10.3 已部署（含风暴循环与拆除活锁两类完成规则）；截至本文档写作时，
  "打开 Photos 即冻结"类（A）已验证修复；v10.3 的 B/C 规则等待下一次风暴实测。

## 2. 环境与版本指纹

| 组件 | 版本 / 指纹 |
|---|---|
| 平台 | Dynabook G83，Intel Core i7-1165G7，Iris Xe 0x9A49 rev01 |
| 系统 | macOS Tahoe 26.7.3（25G342） |
| WhateverXe | 0.8.6 + 本仓库 G83 修订（driver/G83） |
| 显卡驱动包 | WhateverXe Graphics 16.0.32（2026-11-23 安装） |
| 活动 kext（12-03） | `WhateverXe-G83-086-L3.kext` UUID `9310EA88-9B97-3D62-9578-BB686006B310`（v10.3） |
| 显示配置 | 内屏 2560×1440（eDP）+ 外接 Q2790 2560×1440（镜像主屏） |
| 启动参数（相关） | `-disablegfxfirmware -wex-noccs -wex-reset-restore -wex-display-trace …` |

版本语义：v7 = 0.8.6 + 四项 G83 修订（CCS 关闭、CSB 同上下文 detail-0、CDCLK、复位恢复）；
v8 = v7 + CSB 同上下文 detail-4 信号量等待；v10/v10.1/v10.2/v10.3 = v8 + 事件机超时完成规则
的逐级加固（见 §6）。

## 3. 故障现象与时间线

（时间均为北京时间；"风暴"指连续 GPU 复位报告序列。）

| 时间 | 现象 | 分类 |
|---|---|---|
| 11-24 15:50 / 16:04 | RCS 忙批挂起、多次复位、WindowServer 卡死 | B |
| 11-25 09:15 | r113 CSB intake panic（同上下文 detail=0） | A |
| 11-30 18:23 → 18:32 | 熄屏期间风暴（mediaanalysisd），12 份报告后看门狗 panic | B |
| 12-01 11:32 | 唤醒后 13 秒风暴 | B |
| 12-01 12:36 | 打开 Photos 瞬时冻结（同上下文 detail=4 信号量等待，r113 panic） | A |
| 12-01 14:03 | 熄屏期间风暴（约 24 次复位，自行收敛；随后唤醒失败，需强关重开） | B |
| 12-01 18:08 → 18:19 | 傍晚 BGST 分析窗口风暴（**79 次复位**，事件机簿记活锁 11 分钟，panic 重启） | B |
| 12-01 16:47 | 无任何 GPU 报告的 WindowServer 看门狗死锁（拆除活锁） | C |
| 12-02 12:01 / 14:39 | 亮屏期间风暴（媒体分析负载） | B |
| 12-03 09:40 → 本文档 | 稳定运行；v10.3 已部署，等待风暴实测 | — |

另：11-25 至 11-28 曾连续 78 小时零事件（同一驱动+分析服务，负载较低），说明 B 类触发具有概率性，
与具体分析任务/时序相关。

## 4. 分析方法与证据链

1. **失败专用采集**（本仓库 `driver/G83` 内的诊断设施，只在失败路径运行）：
   - 挂起批捕获：ACTHD 周边批字节、PPGTT 映射校验、提交缓存、环形缓冲转储
     （`TGLHangBatch/Pending/Address/Detail/Refs/SubmitHistory`）；
   - CSB 失败转储（按引擎的 CSB 指针、HWSP 复制、事件表）；
   - 恢复记录（每次复位：引擎、索引、复位前后失败计数、完成戳 target/observed）。
2. **事件机观察器（v9 起）**：在 `IGAccelEventMachine::eventTimeout` 上挂只读观察层，
   逐索引记录 (submitted, completed) 事件段与循环计数；v10.2 起补充逐跳审计
   （scheduler/streamer/LUT 字节）。
3. **stackspin 解码**：从 WindowServer 用户态看门狗 spin 中提取阻塞栈（turnstile 链），
   定位持锁线程与等待点。
4. **重启后证据对齐**：panic、spin、gpuRestart 报告与注册表快照（10 秒/次）逐项时间对齐。

关键证据样例（摘要，非原始转储）：

- **B 类首发指令级现场**：RCS 停在 `IPEHR=0x7105000d`（GPGPU_WALKER）后的
  `PIPE_CONTROL`（`0x7a000004`，写立即数 0；失效位含 state-cache invalidate + CS flush），
  EIR/ESR=0，仅 CS 未完成；同批次首个相同序列正常完成，第二个永久挂起。与上游 #200 结论
  （"compute walker 在 EU 上永不完成，PIPE_CONTROL 只是等待者"）一致。
- **B 类复位风暴**：12-01 18:08 风暴 79 次复位全部 `resetOK`，WEX 完成戳
  `target==observed`（83776→84130 持续推进）——硬件活着，但事件机对同一提交的完成事件
  永不终止，循环无出口。
- **B 类锁死**：风暴期间 stackspin 中 63 个用户态 GPU 提交线程阻塞于
  `turnstile waiting for kernel_task`（一个事件机工作循环线程）；WindowServer 120 秒无法
  签到 → 看门狗 panic。栈指向 `IOAcceleratorFamily2` → `AppleIntelTGLGraphics` →
  `eventTimeout`/`checkForProgress`，与上游 #44 的栈一致。
- **C 类拆除活锁**：`IOServiceTerminateThread` 栈为
  `… → IGAccelEventMachine::eventTimeout+0x70 → IGScheduler5::checkForProgress+0xA4`，
  无任何 GPU 报告、无恢复调用，完全一致的 #44 形态。
- **CSB intake 健康性**：失败转储显示 RCS `err=0、retries=0`、读指针=head——A 类之后的
  灾难不在 CSB 丢失；B/C 的根因在事件机簿记。

## 5. 根因

1. **触发（硬件/编译器层）**：Gen12 LP 上 Apple 的 Metal 计算内核（Vision/OCR/SCA 分析）
   在本 GPU 上偶发永不完成（EU 层挂死）。上游 #163 的 CCS 并行问题已由 `-wex-noccs` 规避，
   剩余为纯 RCS 计算挂起，社区无法在本机驱动内根修。
2. **风暴循环**：复位销毁了挂起批次，但其完成事件永远不会到来；内核恢复路径对同一通道
   反复重启；WEX 的"复位后补发完成戳"（恢复完成修复）证明硬件在动，却无法终止事件机的
   超时循环。循环持有加速器全局锁 → 所有 GPU 客户端阻塞 → 看门狗。
3. **拆除活锁**：客户端拆除（GL/CL contextStop、commandQueueStop 路径）在一个属于"正在死亡
   上下文"的时钟戳上等待完成；该戳同样永远不会完成。

## 6. 修复迭代

| 版本 | 提交 | 内容 | 状态 |
|---|---|---|---|
| v7 | （0.8.6 集成） | `-wex-noccs`、CSB 同上下文 detail-0 保留、CDCLK 修复、复位恢复候选 | 已部署并验证 A 类 detail-0 |
| v8 | `7192f8f` | CSB 同上下文 **detail-4 信号量等待** → 原生等待保留路径 | 已部署；12-01 13:40 受控复现验证 |
| v9 | `01a1c56` | `eventTimeout` 只读观察器（事件段/循环计数，`TGLOrphanLive`） | 已部署；12-01 18:08 风暴中四次调用全部因字段不可读被拒（见下一行），观察器本身未取得该风暴的事件段 |
| v9.1 | `557756b` | 观察器字段改读事件机自身（`em+0x28`、`em+0x104+idx*24`），只读 | 已部署（随 v10） |
| v10 | `22acd7d` | 受守卫的孤儿完成：≥3 次超时且 ≥10s、差值 1..2、非显示戳、非模拟、流解析、MMIO ring 空闲、无活跃/待决上下文拥有索引 → 槽位写 `submitted` + `signalStampUpdate`，返回"无通道"结束本周期 | 已部署；12-02 12:01 风暴实测被守卫拦下（差值 3..189 超出 1..2） |
| v10.1 | `94038b3` | 差值守卫放宽为任意正差；逐跳审计字段 | 已部署 |
| v10.2 | `dfa1ed6` | 修复 LUT 读取守卫（kext 地址空间）——v10.1 中 `NoStreamer` 的根因 | 已部署；14:39 风暴被 LUT bug 拦下（修复前） |
| v10.3 | `5d78c17` | 拆除感知：挂钩 `finishEvent`（返回地址识别 contextStop/commandQueueStop 三站点），仅允许"被标记线程正在销毁的上下文"的戳被完成 | **已部署（12-03 09:40 起），等待风暴实测** |
| v10.4 | （工具与参数，无 kext 变更） | `-wex-display-trace` 启用显示追踪；采集工具保存 `TGLTime/TGLTrace/TGLEvent` 键 | 已生效 |
| 审查 | `52887aa`…`75e6775`（分支 `review/g83-orphan-rules-20261203`） | 返回值全宽、拥有者不可读即拒、读写复核与串行化、审计语义、eventTimeout 体锚点、复位关联、拆除差值 1..2、`-wex-no-orphan-storm`、采集键（详见 §12） | **仅 CPU 测试与 RELEASE 构建；未部署、未硬件验证** |

安全原则（贯穿所有版本）：不伪造 GPU 执行、不静默丢弃排队工作、不关闭会导致功能缺失的服务；
完成规则仅在"复位已销毁工作 + 环空闲 + 无活主上下文"或"上下文正在拆除"时作用于簿记；
`-wex-no-orphan-complete` 提供一键关闭；所有决策有审计计数。

副作用与限制：
- 完成规则不修复初始挂起（计算仍会偶发挂死）；
- 若守卫不满足（例如审计字段显示某跳不可读），规则不动作，行为与原生路径一致；
- 规则命中后，挂起的客户端工作以"复位已销毁"语义结束（等待者得到完成，工作本身已丢失——
  这是内核复位语义本身的结果，不是规则引入的）。

## 7. 验证状态

- A 类：受控复现（打开测试图触发 detail-4 事件）后 10 分钟内零 panic、分析任务完成；
- B/C 类：**尚未在 v10.3 下遇到风暴**。12-02 夜间（17:02–次日 09:40，含 12 小时熄屏与
  100+ 张图的分析负载）零事件；12-03 09:40 重启后至本文档写作时运行干净。
- 触发性与时段相关（傍晚 BGST 媒体分析窗口、熄屏后 0–15 分钟、唤醒后 0–3 分钟为高发窗口）。

## 8. 未决项

1. v10.3 的 B/C 规则尚未被真实风暴检验（预期信号：`TGLOrphanLive.completions>0`、
   风暴数秒收敛、WindowServer 不卡）；
2. 初始计算挂起（EU 层）无驱动内根修方案；
3. BCS 在风暴中出现的 `0x0e009002` GTE 信号量等待未独立分析（跨引擎复位善后，社区 #109
   gpurec 方向）；
4. 六个 `tglTahoeDisabledTrials=31` 编译期禁用的试验补丁（completion/indirect/same-tail/
   GSYNC/RPCS）未逐一验证，当前刻意保持关闭；
5. 外接屏唤醒延迟约 7 秒：已定位为 Apple 显示策略层的轮次节奏（驱动调用均 <0.21s），
   WEX 侧无可修项；
6. 12-02 12:01 风暴中曾出现一次恢复完成戳等待超时（`target 0xcc54 / observed 0xcc4a`；原文写作
   12-01 12:01，§3 时间线无该时刻的风暴，审查判断为笔误，需维护者按本机记录核对）；
   设计上禁止在恢复锁内重试，暂不处理。审查后的孤儿规则对“本通道自身复位后其恢复戳未到达”
   的情形放行（§12），这仍需实测。
7. 外部审查（§12）的未决项：B 类规则无法区分“被复位销毁”与“仍保留在原生队列中”的工作；
   拆除站点返回址未做字节锚定；`slotSeen` 是否即 `waitForStamp` 轮询的地址未验证。

## 9. 复现与采集指引（供审查者）

- 触发条件：导入新图片到照片图库（给媒体分析队列新鲜负载），随后熄屏/空闲或唤醒；
  傍晚 BGST 全分析窗口（约 18:00）触发概率较高。
- 采集：`tools/tgl-capture`（本仓库）每 10 秒保存注册表快照（含失败套件与追踪键）；
  事件机观察器数据 `TGLOrphanLive`、恢复记录 `TGLRecoveryLive`、显示追踪 `TGLTime*`。
  （审查发现：`9382828` 之前失败快照并未包含 `TGLOrphanLive`/`TGLOrphanObserveReady`。）
- 关键源码：`driver/G83/WhateverXe/kern_tgl_orphan.hpp`、`kern_tgl_recovery.hpp`、
  `kern_tgl_csb.hpp`、`kern_xe.cpp`（eventTimeout/finishEvent 挂钩与安装锚点）、
  `tests/tgl_orphan.cpp`。
- 锚点（针对 16.0.32 加速器）：`IGAccelEventMachine::eventTimeout` 0x15F22、
  `finishEvent` 0x15E90、`IntelAccelerator::signalStampUpdate` 0x2AB4E、
  stamp LUT 0xA0280/0xA0290；拆除站点返回址 0x6956F / 0x56AD / 0x2F25F。

## 10. 上游与社区参考（截至 2026-12-03，均未合并到上游主干）

- b00t0x/WhateverXe #163（CCS 多上下文并行，`-wex-noccs` 来源）、#200（Geekbench/计算
  walker 在 EU 上永不完成）、#171、#239、#249（复位成功≠工作完成）;
- #44（eventTimeout → checkForProgress 拆除活锁；社区 Fix 1/Fix 2 为方向参考，验证极薄）；
- #109 SaqibAlMalik `tgl-stability`（stampfix 自述不覆盖真重启循环；gpurec 的兄弟引擎恢复/
  HWS_PGA 重建为后续候选）；
- #167（与本机 A/B 机制相同的早期报告，含同期补丁）；
- 0.8.7（2026-12-01 合并）明确不修 #163/#200；#273 显示同类风暴在 0.8.7 仍可复现。

## 11. 数据边界

本文档为脱敏摘要：不包含序列号、原始诊断报告、GPU 内存转储、完整反汇编或任何凭据。
原始报告与采集数据仅保存在维护者本机（`local/`，不随仓库发布）。所有结论标注了证据来源；
"推断"与"观察"在文中已分别表述。

## 12. 外部审查记录（2026-12-03，分支 `review/g83-orphan-rules-20261203`）

审查者：Claude Opus 5.5（Claude Code），受维护者委托。只在本仓库工作；未接触任何真实机器，
未改 EFI、未部署、未重启；`local/` 在审查主机上不存在，也未读取任何私有证据。
上游信息只取自 b00t0x/WhateverXe 的公开 issue（截至 2026-12-03，共 266 个）。

### 12.1 验证级别（逐项区分，不混算）

| 级别 | 本次做到的 | 没做到的 |
|---|---|---|
| CPU / 模拟 | `tests/tgl_orphan.cpp` 改为驱动生产判定模板（ASan/UBSan，C++14 与 C++17 各跑一遍）；`tgl_recovery` 加入复位关联断言；`boot_arguments` 通过。完整套件 198 通过 / 29 失败，失败集合与审查前基线**逐项相同**：24 个为 x86 夹具在 arm64 上 “Bad CPU type”，4 个为 x86 内联汇编无法在 arm64 编译，1 个（`display13_tc_lightup`）在 arm64 上 SIGILL | 审查主机是 arm64（macOS 27，无 Rosetta），**x86 CPU 套件未运行**；78 个需原版二进制的回放全部跳过（主机上没有 Apple 驱动） |
| 构建 | RELEASE kext 每个提交都交叉编译通过（x86_64，MacKernelSDK `05094e5`，Lilu 1.7.2 头文件）；反汇编确认返回值修复 | DEBUG 构建在审查前就失败：`processTGLAccelerator` 静态栈帧 6360 B 超过 6144 B 预算（与本次无关，未修） |
| 真实硬件 | **无** | 所有守卫在真实风暴下的命中/拒绝情况、`slotSeen` 地址正确性、拆除站点 |
| 长期稳定性 | **无** | — |

需要维护者回到 x86 机器执行：`python3 tools/test.py`（应全绿）、`--accelerator`/`--ioaccel` 的
`tgl_recovery_native` 等回放、DEBUG/RELEASE 构建；再按 §12.6 的指标做实机验证。

提交中间状态说明：`8a2e60a`…`c7b1dc9` 之间 `tgl_recovery` 无法编译（抽取的生产函数引用了新全局），
由 `75e6775` 修复；二分查找时请跳过这段。

### 12.2 孤儿完成规则的发现与处理

严重度：高 = 可导致崩溃或把活工作标为完成；中 = 守卫可被绕过或证据被误读；低 = 诊断或健壮性。
行号指审查前的 `main@ce4b049`。

| # | 严重度 | 位置 | 发现与证据 | 处理（验证级别） |
|---|---|---|---|---|
| O1 | 高 | `kern_xe.hpp:910-912`，`kern_xe.cpp:442,560` | 两个包装器返回 `int`。原生 `eventTimeout` 返回通道指针（`docs/REVIEW.md` 静态表：reason 6 在 `0x16120..0x1614C` 返回 `context+0xB8`；`tests/tgl_recovery_native.py` 以指针返回声明）。反汇编：RELEASE 的 `wrapTGLOrphanFinish` 为 `movl %eax,%ebx … movl %ebx,%eax`，丢掉原生返回值高 32 位；DEBUG 的 `wrapTGLOrphanTimeout` 把通道指针经 `movl` 存栈再零扩展返回，reason 6 时 IOAccel 会拿到非规范地址。RELEASE 的 timeout 包装器碰巧没动 rax，属编译器偶然 | `52887aa`：返回 `void *` / `uint64_t`，反汇编确认 rax 全宽透传（构建级） |
| O2 | 高 | `kern_xe.cpp:428-434,488-491` | “无活跃/待决上下文拥有索引”在**读不到时被当作成立**：调度器 vtable、`+0x198` 槽、`ctx+0xB8`、`ch+0x20` 任一不可读，active/pending 保持 NULL 或 `owns()` 返回 false，规则照样写槽。vtable 槽也未核对是否为 `getActiveContexts` | `8252a05`：三态 owns；只在 `vtable+0x198 ==` 安装期解析出的 `IGScheduler5::getActiveContexts`（锚点审计 `0x380EC`）时才调用；否则 `OwnerUnknown`（bit 10）拒绝。反例先在旧代码上失败（CPU） |
| O3 | 中-高 | `kern_xe.cpp:444-461,516` | （a）观察表无同步，多个线程对同一 idx 的 `observe()` 可撕裂 Episode，使不足 10 s 的事件段被判为循环；（b）`sent`/`*slot` 在判定开头读，中间经过 `getActiveContexts` 等多跳，最后无条件写 `slot=sent`。若期间槽前进（工作活着）会把仍在执行的戳一并完成；若有新提交，会用旧 `sent` 覆盖更新的完成值（戳回退） | `776df7d`：非阻塞闸门（忙则 `Contended`，走原生，不改表）；写前重读 stamps 指针、槽指针、submitted、槽值，任一变化即 `Changed` 走原生。残余窗口为重读到存储之间的几条指令（CPU） |
| O4 | 高（设计） | 整条判定 | §6“安全原则”与 `22acd7d` 写明只在“复位已销毁工作”时动作，但**代码与任何复位都无关联**。熄屏时被显示事件挂起的工作、跨引擎依赖（风暴中的 BCS `0x0e009002` 信号量等待）、v8 路径移入原生等待队列的工作，都满足“环空闲 + 端口无拥有者 + 10 s 不动” | `8a2e60a`：要求本事件段内有一次 WEX `resetOK`（`NoReset`，bit 13）；`7e6bdc2`：本通道自身的复位可早于事件段至多 10 s（WEX 恢复会给受影响索引加戳，若该戳不到达则形成新事件段，见 §8.6、上游 #249）；`75e6775`：记录点改在包装器的复位后时钟采样（CPU）。**这只收紧准入，不证明销毁**，见 O5 |
| O5 | 高（设计，**未解决**） | 整条 B 类规则 | 现有守卫（含本次新增）**无法区分**“被复位销毁的工作”与“仍保留在原生队列、之后会执行的工作”。具体途径：①v8 的 detail-4 信号量等待由原生 `moveItemToWaitQueue` 保留（`kern_tgl_csb.hpp:101`）；②上游 #137/#273：一个通道复位时，另一通道持续 “no channel associated” 的 GPURestartSkipped；③上游 #75：工作被提交到未启用的 CCS 环（环寄存器全 0 时判为“空闲”）。风暴期间复位持续发生，复位关联会成立。仓库自己在 `validation/upstream-109-anchor-audit-20261113.json` 的 `stampfix_decision` 判定同一机制（`slot=submitted`+`signalStampUpdate`）“不成立，不得移植”；v10 采用了它，但 §6 没有说明与该决定的关系 | **未改默认值**。新增 `-wex-no-orphan-storm`（`2733661`）：只保留拆除豁免、关闭 B 类，默认行为不变。建议见 §12.5 |
| O6 | 中 | `kern_xe.cpp:495-502` | 拆除豁免**只在**“将死上下文正挂在 execlist 端口并拥有该索引”时改变结果，即硬件仍持有该上下文；没有复位/停机证明它不在执行。若 GPU 之后仍写该上下文的缓冲区，而拆除已释放这些缓冲区，会出现 GPU 写入已释放内存。v10.1 的“任意正差”是从 B 类数据得出的，却被拆除路径继承；其来源（#44 社区 Fix 2）规定 1..2，唯一一次实测差值为 1 | `cabed98`：豁免路径差值上限 2（CPU）。“未停机即完成”的风险**保留**，见 §12.5 |
| O7 | 中 | `kern_tgl_orphan.hpp:106`，`kern_xe.cpp:455` | 审计语义错误：①事件机跳读失败记为 `NoStreamer`（`UnusableIdx` 定义了但从未使用）；②streamer 未解析时环根本没读，却报 `RingBusy`。因此 `94038b3` 记录的 12-02 12:01 `lastReason=0xA6` 中的 RingBusy **不能**说明那次风暴环忙 | `d0d1721`：跳读失败 → `UnusableIdx`；未读的环 → `RingUnreadable`（CPU）。私有解码工具需更新 |
| O8 | 中 | `kern_xe.cpp:13251-13256` | 安装只校验三个符号偏移和两段序言；判定使用的 LUT `0xA0280/0xA0290` 与 `accel+0x1250` 是常量，没有绑定到二进制 | `2589efe`：安装前比较 eventTimeout 体内 `0x15F5D`/`0x15F67` 两条 RIP 相对 LEA 与 `0x15F7B` 的 `mov 0x1250(%rax)`（取自锚点审计）。LEA 位移在 kext 内部，不被加载器重定位，可逐字节比较；复位轮询安装器跳过被重定位的导入调用位移，处理正确。漂移时不安装（`TGLOrphanObserveReady=false`）（CPU，字节本身未在本次重新读取二进制） |
| O9 | 中（**未解决**） | `kern_tgl_orphan.hpp:45-49` | 三个拆除返回址（`0x6956F/0x56AD/0x2F25F`）与 hwctx 偏移（`0x1298/0x1128/0x6A8/0x6B0`）没有安装期字节校验；只靠三个符号偏移间接推断是同一二进制。返回址匹配本身在内联/尾调用下仍成立的前提，是调用点是普通 `call`（返回址即下一条指令）；若某站点被编译为尾调用，就不会有该返回址，结果是“不标记”（安全方向） | 需要原版二进制取字节，审查主机没有。建议在安装期校验各站点 `RA-5` 为 `E8` 且目标为 `finishEvent`（或对应的间接调用形式），并校验读取 hwctx 的指令 |
| O10 | 低 | `observe()` | “≥3 次超时”按调用计数，不按周期：多个等待者对同一戳超时，会在一个周期内凑满 3 次；真正的下限是 10 s | 记录，未改 |
| O11 | 信息 | — | 返回 NULL 与原生 reason 1–5 的约定一致（`0x1610B..0x1611F` 返回 NULL；IOAccel 记录 GPURestartSkipped 后重新等待，见 #44、#273 日志）。因此**能否终止循环完全取决于写入的槽是否就是 `waitForStamp` 轮询的地址**。#44 Fix 2 在其机器上核对过 `slot == getStamps() + idx*64`；本仓库读的是 `*(em+0x28)[idx]`，两者是否相同**未验证** | 实机核对 `TGLOrphanLive.slotSeen` |
| O12 | 信息 | — | `signalStampUpdate` 在 eventTimeout 入口调用的可重入性：`docs/REVIEW.md` 记录原生 reason 1 路径在 eventTimeout 内做显示戳更新，可作旁证，但未确认是同一函数 | 未验证 |

测试契约（任务第 4 项）：审查前的测试只覆盖辅助函数，生产判定路径没有任何 CPU 覆盖。`0465813` 把判定
原样移入 `TGLOrphan::evaluate/enter/leave`（Env 参数化，内核实现读写顺序不变），测试改为在假内核地址的
16.0.32 对象图上跑生产模板。每个修复的反例都先在旧代码上于行为断言处失败，再修复。原有断言全部保留。
`tests/README.md` 补了契约条目（`c7b1dc9`）。

### 12.3 恢复完成戳（`resetAndResume`）

- `resetOK && affected` 条件、单次 1 s 等待、超时只记一次失败不重试，与 `tgl_recovery` 契约和 donor 一致；
  在 IOAccel 恢复锁内不重试是正确的。§8.6 的超时情形现在由孤儿规则的“本通道复位”关联覆盖（O4），
  而不是在锁内重试。
- 低：`TGLRecoveryLive` 只保存**前 16 条**记录（`kern_xe.cpp:393` `n<16`），79 次复位的风暴后段不会落盘；
  `22acd7d` 中 “83776→84130 持续推进” 的依据需维护者核对。建议改为“前 8 条 + 最近 8 条”环形保存，
  但 `src/RecoveryState.hpp` 与私有工具依赖现有布局，未改。
- 证据不一致（需维护者核对）：`22acd7d` 称 79 次复位都作用于 idx 16 且恢复戳 `target==observed`，而事件机仍在
  该索引上超时。若恢复戳增加的正是该索引的 submitted，槽到达后差值应为 0；两者同时成立意味着恢复戳与事件机
  槽不是同一内存，或两组数据来自不同索引。这正好关系到 O11。

### 12.4 文档一致性

| # | 位置 | 问题 | 处理 |
|---|---|---|---|
| D1 | §6 v10 行 | 写“正差”，实际 v10 是 1..2（正差是 v10.1） | 已改 |
| D2 | §6 | 缺 `557756b`（观察器字段更正）；v9 行称“采集到 18:08 风暴数据”，但 `557756b` 说该风暴中四次调用全被拒 | 已补行并改写 |
| D3 | §3/§4 与提交 | 79 次复位风暴：§3/§4 写 12-01 14:03，`22acd7d` 写 12-01 18:08 | **已按本机私有记录核对**：79 次复位=12-01 18:08→18:19；14:03 那次约 24 次且自行收敛。§3/§4 已更正 |
| D4 | §8.6 | “12-01 12:01” 在时间线中不存在，疑为 12-02 12:01 | 已标注 |
| D5 | §9 | 称采集工具保存 `TGLOrphanLive`，实际没有 | `9382828` 修复工具 |
| D6 | §6“安全原则” | 声称只在复位销毁后动作，代码当时并未执行这一条（O4）；与仓库此前的 stampfix 否定结论未作调和（O5） | 本节记录 |
| D7 | `deployments/g83-current/README.md`、`docs/Maintenance.md` | 仍描述 11-30 的 0.8.6+v7，未记录 v8–v10.3 的部署与 UUID `9310EA88…`，与根 AGENTS.md “更新指纹”的要求不符 | 未改（部署事实只有维护者能确认） |
| D8 | `kern_tgl_orphan.hpp` 头注释 | 仍写 “gap of 1..2” | `d0d1721` 已改 |

### 12.5 结论：B 类规则在现有证据下不应视为可上线；替代方案

**结论**：拆除豁免（C 类）在 `cabed98` 后可以保留，但仍需实测；B 类（风暴、无拥有者）在现有证据下
**不应视为已可上线**。理由见 O5：守卫只证明“硬件此刻不在执行它、且它已停 10 s 并经历过一次复位”，
不能证明这笔工作不会再被提交执行；把它标为完成，就违反了本仓库“绝不伪造 GPU 完成”的约束。仓库在
2026-11-13 已对同一机制作出否定结论。审查没有改默认值（这是部署决定），提供以下选项：

1. **立即可用（无需重编，审查分支构建后）**：启动参数加 `-wex-no-orphan-storm`，只保留 C 类。
   代价是 B 类风暴回到原生行为（可能再次升级为看门狗）。照片/媒体分析服务保持启用。
2. **让 B 类可证明的守卫（需原版二进制与实测）**：
   - 索引的原生队列状态：`q = *(sched+0xAA0+idx*8)`，`q+0x4000` 为退休游标（`kern_tgl_csb.hpp` 注释），
     #44 Fix 1 使用 `q+0x4048` 作为已推送位置。要求“该索引没有任何未退休且未提交到端口的项、等待队列中无该
     索引的项”，前提是先从 donor 确认这些布局；
   - 复位与引擎对应：只认销毁了该索引所属引擎（或同一 render 复位域）的复位，而不是任意 `resetOK`；
   - 读取 `RING_CTL`（引擎基址 +0x3C）：环未启用时拒绝（#75 型：工作提交到未启用的引擎）。
3. **C 类的加固**：在完成之前让原生 `haltCommandStreamer`（`0x56978`，仓库已锚定）停住该引擎，或要求本事件段内
   有该引擎的复位，以确保将死上下文不在执行；否则释放的缓冲区仍可能被 GPU 写入。
4. **更根本的方向**（不在本次范围内）：初始 EU 挂起无法在驱动内根修（§5）；上游 #163 的 CCS 关闭已在用；
   #109 的 gpurec 兄弟引擎恢复是 B 类“复位不收敛”的候选方向，同样需要实测。

### 12.6 实机验证时应看的指标

- `TGLOrphanObserveReady=true`（新锚点通过）；`TGLOrphanLive.lastReason` 的新位：
  bit 9 UnusableIdx、10 OwnerUnknown、11 Changed、12 Contended、13 NoReset、14 StormOff；
- 风暴中若完成：`completions` 增加的同时，`slotSeen` 是否等于 `getStamps()+idx*64`（O11）；完成之后该索引
  是否再出现提交/完成（出现则说明被完成的工作并未被销毁，应立即关闭 B 类）；
- 拆除中若完成：完成后 GPU 是否报页错误或出现新的 gpuRestart；
- 对照：`-wex-no-orphan-storm` 与不加时各自的风暴收敛情况。

### 12.7 上游 issue 与仓库内未修问题（全量梳理）

按与 G83（TGL 9A49 / Tahoe 25G342，本仓库 v7–v10.3）的相关性排列。“状态”指本仓库，非上游。

**A. GPU 挂起 / 复位不收敛 / 孤儿戳（与本次审查直接相关）**

| Issue | 要点 | 与 G83 的关系 / 状态 |
|---|---|---|
| #44 | eventTimeout→checkForProgress 拆除活锁；社区 Fix 1（队列推送/退休守卫）与 Fix 2（拆除完成，差值 1..2） | v10.3 的来源；本次把差值收回 1..2；Fix 1 的队列守卫未移植（§12.5-2） |
| #109 | SaqibAlMalik 的 gpurec/stampfix/no-posh | stampfix 曾被本仓库否定；gpurec 待研究 |
| #249 | TGL-H35 9A49、25G342：复位成功但戳停在目标以下，随后 78 次 reason 4 NULL | 与 G83 B 类同形；本次“本通道复位”关联专门覆盖；91270 的复位轮询防御补丁（全 1 读回）未整合，建议评估 |
| #267 | TGL 9A49：RCS 空闲（HEAD==TAIL）但有未完成戳（sig 801），复位后所有环未启用（sig 1000） | 正是 B 类守卫会放行的“环空闲+有戳”状态，但**发生在任何复位之前**——复位关联（O4）会拦住首次；之后的复位会使关联成立，说明 O5 的风险真实存在 |
| #273 | RPL，mediaanalysisd 风暴：通道 24 复位、通道 15 一直 “no channel associated” | 与 G83 B 类同机制、跨通道孤立；上游的规避是关闭分析服务（本仓库约束不允许） |
| #137 | TGL VCS0 故障复位循环，RCS/BCS 的 idx 1/16 被孤立 | 跨引擎孤立；G83 风暴的 idx 16 与 BCS 戳号相同，值得核对 |
| #200、#163、#25 | 计算 walker 在 EU 上永不完成；CCS 并行 | B 类触发源；`-wex-noccs` 已在用；无驱动内根修 |
| #75 | VideoToolbox 工作提交到未启用的 CCS 环 | O5 的途径 ③；G83 启用 noccs，需确认无 CCS 戳 |
| #126、#166、#172、#239、#62、#171、#40、#139 | 各平台的 RCS/BCS 挂起与看门狗；#62 为 WebRTC 拆除 + POSH 提前释放 | 同类问题，均无已验证的根修；#62 的 drain-before-free 与 POSH（#47）相关 |

**B. CSB intake（A 类）**

| Issue | 要点 | 状态 |
|---|---|---|
| #213（维护者报告） | 同上下文 detail-0 被拒 panic | v7 已修并验证 |
| #262 | **另一台 G83/HS**，Sequoia，AVC 解码时 VCS（e=1）`raw=0x3800000038028` 被拒 panic | 用本仓库 `TGLCSB::classify` 离线解码为同上下文 detail-0 → `ElementComplete`，即 v7 路径会接受；但 v7 只在 RCS 上验证过，**VCS 上的提升项校验未实测**。上游 0.8.6 无此修复，适合作为上游贡献 |
| #197、#203 | Deep Idle 唤醒后 `resetOnWake` 强制重置 CSB 指针 → EL-null | 本仓库 `wrapTGLCSBWake` 仍无条件 `tglCSBInitialize`（`kern_xe.cpp:16508`）；G83 目前未启用 S0ix，暂不触发；若启用 Deep Idle 需先移植 91270 的 retained-CSB 修复 |

**C. 显示**

| Issue | 要点 | 状态 |
|---|---|---|
| #284 | **G83** 内置 HDMI 色彩错乱（显示器 EDID 声明 YCbCr），USB-C 与 Windows 正常 | 与 #120/#155/#268/#74 同类（combo PHY HDMI 像素格式）；本仓库未修。维护者的 Q2790 若走 HDMI 且正常，可作对照 |
| #209 | **G83/HS** 的 Sharp SHP14B8 eDP（MAX_LINK_RATE=0）黑屏，有硬件验证的补丁 | 与本机面板不同时不受影响；属 G83 平台变体 |
| #245 | TGL eDP 全屏翻页闪烁 | 与维护者的 UU 闪屏 / SyncFlip mode 1 相关；SyncFlip 1.0.5 路由仍为 NotSeen（`ce4b049`） |
| #244 | 启动 FB enable 后 3.9 s 停顿 | 可用 `-wex-display-trace` 在本机复核 |
| #111、#256 | 硬件光标条纹 | 未在本机记录 |
| §8.5 | 外接屏唤醒约 7 s | 已定位在 Apple 策略层 |

**D. 用户态 Metal / 媒体 / 策略**

- #276/#277：0.8.7 + Graphics 0.4.6 的 WebKit.GPU 策略缺 `CS` 依赖。**若升级到 0.8.7/0.4.6 必须一并处理**；
- #280、#147、#259：Graphics 的 `renderPass→dladdr` 开销与 CA 栅栏超时（0.4.6 起已改）；
- #232、#187：libigc 编译器崩溃（计算/像素着色器），与媒体分析负载可能相关，属用户态；
- #48：`-disablegfxfirmware` 导致 FairPlay（ME not loaded）；
- #23、#129、#96、#92：VA 崩溃，本机 VA 仍处于隔离状态。

**E. 电源**：#157（SafeForceWake panic）、#86、#265。本机未部署 S0ix，暂不适用。

**F. 仓库内日志/文档记录的未修问题**（`docs/Findings.md`、`Validation.md`、`Maintenance.md`、`BCS.md`、§8）

1. 初始 EU 计算挂起：无驱动内根修（§5、§8.2）；
2. BCS `0x0e009002` 信号量等待与跨引擎善后（§8.3、`docs/BCS.md`），已有采集能力但缺实机现场；
3. 内存持续增长 / POSH 生命周期（Findings §1，上游 #47）：未在本机验收；
4. UU 闪屏：mode 1 有改善，未逐次计数；SyncFlip 1.0.5 路由 NotSeen；
5. VA 包隔离中，硬件解码不可用（与 #75/#262 的视频引擎问题相关）；
6. 六个 `tglTahoeDisabledTrials` 试验补丁未验证（§8.4）；
7. 部署说明与维护文档的指纹过期（D7）；
8. DEBUG 构建超过栈帧预算（§12.1）；
9. 本次审查的 O5、O6 剩余风险，O9、O11、O12 待实机或原版二进制核对。

### 12.8 自检问题

**1. 我的修改是否可能让一笔仍然活着的 GPU 工作被标记为完成？**
本次修改本身只在一个方向上改变准入：每个守卫都只会把原本放行的情形改为拒绝（O2/O3/O4/O6、`StormOff`），
没有新增任何写路径或写入值。唯一放宽的是 `7e6bdc2`，而它是相对 `8a2e60a` 新增的复位关联放宽，对比
`main@ce4b049` 依然更严。证据是 CPU 测试：每个新守卫都有反例，先在旧代码上于行为断言处失败。但这**不等于**
规则不会完成活工作：O5、O6 指出，原有的 B 类与 C 类规则在本次修改之后仍可能完成仍会执行或仍在执行的工作。
这是现有设计的剩余风险，本次没有消除，只提供了 `-wex-no-orphan-storm` 和 §12.5 的替代方案。

**2. 真实风暴中不命中时，行为是否与原始代码完全一致？**
原生调用路径一致：未命中时同样调用原生 `eventTimeout`/`finishEvent`，参数不变，返回值现在全宽透传。在 RELEASE
构建下，timeout 包装器原本就没有截断（偶然），finish 包装器原本会截断，现在不再截断。因此若原生 `finishEvent`
返回 64 位值，修复后的行为是修正，不是改变。差异有三处，都只发生在 WEX 自己的簿记中，不触及 GPU 或原生状态：
① 观察表在并发时可能跳过一次记录（`Contended`）；② `lastReason` 的位含义修正；③ `wrapTGLRecovery` 多写两个时间戳。
另外，若 eventTimeout 体的新锚点与二进制不符，规则整体不安装。这时观察器也不再运行，这一点比原来更保守。

**3. 哪些结论只能由维护者在本机实测确认？**
新锚点字节是否与本机 16.0.32 一致（`TGLOrphanObserveReady`）；`slotSeen` 是否即 `waitForStamp` 轮询的地址
（O11）；B 类被完成的工作是否确实已被销毁（§12.6 的“完成后是否再执行”）；拆除完成后有无 GPU 页错误（O6）；
复位关联在 G83 风暴中能否成立（是否每个事件段内都有 `resetOK`）；§12.3 中 idx 16 数据矛盾的解释；D3 的日期；
#262 的 VCS 同上下文完成在本机是否出现；以及 x86 上的完整 CPU 套件与原版回放。

## §12.x 维护者跟进（2026-12-03 下午，供复审）

针对审查遗留项的处理：

| 审查遗留项 | 处理 |
|---|---|
| D3 日期矛盾 | **已按私有记录核对并更正**：79 次复位=12-01 18:08→18:19；14:03 约 24 次自收敛（§3/§4 已改） |
| 三个拆除站点返回址未字节校验 | **已补齐**：新增 `TGLOrphan::SiteCalls`/`verifySite`，安装期校验 RL-5 处 `E8` 调用、其位移目标=finishEvent(0x15E90)、RL-10 处 `movl $reason,%edx` 立即数；不通即不安装（`TGLOrphanObserveReady=No`）。**已用本机 16.0.32 二进制实测三站点全部 PASS**（0x6956F/0x56AD/0x2F25F，位移目标均为 0x15E90）。 |
| hwctx 偏移（参考值 vs 本机） | **已核实**：GL 站点后读 `ctx+0x1298`、CL 读 `ctx+0x1128`、CommandQueue 函数体内读 `ctx+0x6A8/0x6B0`，与参考实现一致。 |
| 部署文档停留在 v7 | **已更新** `deployments/g83-current/README.md`：v10.3/v10.5 指纹、审查结论、`-wex-no-orphan-storm`、显示追踪参数。 |
| 拆除豁免的缓冲区风险（GPU 仍可能持有将死上下文） | **接受并记录**：现有守卫（被标记线程内、戳属于将死上下文、同事件段≥3 次超时且≥10s、差值 1..2、**MMIO 环空闲**、非显示/模拟）已把"环内有活工作"排除；跨引擎（BCS 独立环）的残留风险暂无低成本判据，保持现状并在风暴实测中观察。 |
| DEBUG 构建栈预算超限 | 预存在（6364B > 6144B），与本次改动无关，未处理。 |

复审入口：分支 `review/g83-orphan-rules-20261203` 的 14 个提交已合入 `main`；维护者跟进提交在其后。
