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
| 12-01 14:03 | 熄屏期间风暴（79 次复位/11 分钟后 panic，含 63 个 GPU 线程被锁） | B |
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
- **B 类复位风暴**：12-01 14:03 风暴 79 次复位全部 `resetOK`，WEX 完成戳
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
| v9 | `01a1c56` | `eventTimeout` 只读观察器（事件段/循环计数，`TGLOrphanLive`） | 已部署；采集到 12-01 18:08 风暴数据 |
| v10 | `22acd7d` | 受守卫的孤儿完成：≥3 次超时且 ≥10s、正差、非显示戳、非模拟、流解析、MMIO ring 空闲、无活跃/待决上下文拥有索引 → 槽位写 `submitted` + `signalStampUpdate`，返回"无通道"结束本周期 | 已部署；12-02 12:01 风暴实测被守卫拦下（差值 3..189 超出 1..2） |
| v10.1 | `94038b3` | 差值守卫放宽为任意正差；逐跳审计字段 | 已部署 |
| v10.2 | `dfa1ed6` | 修复 LUT 读取守卫（kext 地址空间）——v10.1 中 `NoStreamer` 的根因 | 已部署；14:39 风暴被 LUT bug 拦下（修复前） |
| v10.3 | `5d78c17` | 拆除感知：挂钩 `finishEvent`（返回地址识别 contextStop/commandQueueStop 三站点），仅允许"被标记线程正在销毁的上下文"的戳被完成 | **已部署（12-03 09:40 起），等待风暴实测** |
| v10.4 | （工具与参数，无 kext 变更） | `-wex-display-trace` 启用显示追踪；采集工具保存 `TGLTime/TGLTrace/TGLEvent` 键 | 已生效 |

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
6. 12-01 12:01 风暴中曾出现一次恢复完成戳等待超时（`target 0xcc54 / observed 0xcc4a`）；
   设计上禁止在恢复锁内重试，暂不处理。

## 9. 复现与采集指引（供审查者）

- 触发条件：导入新图片到照片图库（给媒体分析队列新鲜负载），随后熄屏/空闲或唤醒；
  傍晚 BGST 全分析窗口（约 18:00）触发概率较高。
- 采集：`tools/tgl-capture`（本仓库）每 10 秒保存注册表快照（含失败套件与追踪键）；
  事件机观察器数据 `TGLOrphanLive`、恢复记录 `TGLRecoveryLive`、显示追踪 `TGLTime*`。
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
