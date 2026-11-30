# 现场证据与问题拆分

2026-11-30 [#249 与 G83 的证据比较](Issue249-20261130.md)：**成立**：历史上复位可成功返回，但后续仍有未完成工作；旧版自然负载窗口通过。**证据不足**：本机和上游是否丢失了同一类工作、0.8.6 是否已长期稳定。复位寄存器步长错误已用独立测试确认并在源码更正，未部署。

观察日期：2026-11-12，时区 UTC+8。以下仅发布脱敏的汇总结论。

## 2026-11-16：实际 CSB 路径复核与本机采集

- **不成立〔精确部署二进制静态〕：**将报告的 `LastContextSwitchReason` 归因于
  WEX legacyEntry。实际打印路径来自原生保存的执行列表状态；历史原因不等于当前等待。
- **不成立〔限6个精确二进制CPU串行正例〕：**已接受的 signal-semaphore wait
  直接丢掉未完成工作。实际消费、保留、依赖求值、准备提交链通过；24个拒绝反例
  没有完成或提交。真实 IRQ、并发、依赖生产者进度仍未验证，不是 M2 全面排除。
- **成立〔既有日志〕：**channel29 在首个记录到的 restart 前约3.019秒已报进度错误。
  **部分成立〔静态＋现场〕：**默认表把29映射为CCS；缺故障时flags，不能仅凭
  “Multiple channels per index”确定默认表生效。因此“所有CCS问题都始于RCS reset后”
  需要收窄，后续优先核对跨引擎依赖和通知链。
- **成立〔代码＋CPU契约测试＋本机一次性采集〕：**新增无SSH依赖的只读
  `tools/hang-capture.sh`，有dry-run、时间窗、命令超时、不可用状态和私有输出权限。
  没有开启远程登录、部署驱动、改变模式或主动复现；它不增加内核观测能力。

见 [偏移与回放边界](Incident-20261116.md#1624-后续复核标签来源任务保留与跨引擎时间线)
及 [聚合验证](../validation/csb-native-followup-20261116.json)。

## 2026-11-16：26ec608 第 0 步与整机只读巡检

- **不成立〔两份 RCS 整机现场〕：**采样时正在硬件事件等待上的 M1/M1′；两份
  RING_CTRL 等待位均清，未打印 stuck-event/DE_RRMR 条件段。第一次部分符合 E1，
  第二次部分符合 M2；原始 CSB 故障序列缺失，尚未形成可部署的根因修复。
- **成立〔静态＋只读〕：**对精确部署 WEX 核对了 raw 双字和 q[44] 的写入位置。
  当前只保存 5 条启动早期 CSB，不能把当前 SingleChannelIndex=0 或更早启动的
  root 数据当成事故时状态。见 [详细分流](Incident-20261116.md#26ec608-审查后的第-0-步直接解码已有现场)。
- **成立〔整机时间关联〕：**当前启动有 9 次显示事务提交失败；其中 6 次在
  15:12:07 熄屏及 15:12:22 恢复背光附近，后一个窗口返回
  `IOPRESENTMENT_METHOD_FAILURE / 0x2e3`，即 `kIOReturnNoPower`。与断电时序吻合，
  不能直接认定新缺陷；无新增 GPU 报告，不作新的 RCS hang 计数。
- **成立〔日志〕：**当前启动有 14 条 MTLCompilerService 沙箱拒绝、2394 条
  mediaanalysisd 编译请求失败；两者没有逐请求对应证据。CPU HEVC 处理已有采样支持，
  “它占总负载主体”仍缺定量对照。不能为清日志而全局放宽安全设置或恢复 VA。
- **成立〔只读枚举／短采〕：**X86PlatformPlugin、调频、核心 C6 工作；SSD
  SMART/TRIM 正常；RTS522A 已绑定驱动。系统睡眠仍为禁用，TF 读写/唤醒未验收。
  电池上报满充容量约设计值 44%、Check Battery，尚未独立验证 EC/SMC 准确性。
  采样时两屏上报 asleep，插件 flip 计数未增；本次功耗/CPU 不作为可见 UU 性能基线。
  详见 [整机摘要](../validation/system-audit-20261116.json)；原始日志仅保存在 local。

## 2026-11-16：两次 RCS→CCS 显示卡死

- **成立〔整机〕：**09:58:11 与 11:03:38 各出现一次 RCS 进度失败；两次首个
  `GPU hang` 都是 WindowServer hardware context 6，最后 context switch reason
  为 `ELEMENT_SWITCH | WAIT_ON_SCANLINE`，POSH LRCA 非零且相同。用户分别于
  10:04、11:05 手动重启；AppleSMC 记录 `Previous shutdown cause: 5`，无新 panic
  或 watchdog spin。
- **成立〔整机〕：**第二次在 RCS reset 之后出现 Windows App 的 CCS context 185
  反复挂起；RCS 报告在 11:03:42 时 ring 已空、仅 CS 未完成，09:58 报告则停在
  PIPE_CONTROL。恢复循环多次出现 `no channel associated`，直到手动重启。
- **成立〔整机＋磁盘〕：**两次卡死及当前启动都运行实际 ESP 上的旧 WhateverXe
  0.8.0 `df96a2ca…d3`；仓库中的 0.8.2 `fbd0495d…e79` 只写在数据盘工作副本，
  没有同步到 `/Volumes/EFI/EFI/OC/Kexts`。不能声称 0.8.2 已部署或已被本次故障排除。
- **证据不足：**初始故障是 POSH 生命周期、共享 GDRST 影响兄弟引擎、显示/扫描线
  停摆还是 0.4.3 Metal 释放路径，仍未区分。`WAIT_ON_SCANLINE` 只是最后一次
  context switch 原因，不能单独解释为欠载。
- 详细时间线、报告字段与边界见 [Incident-20261116](Incident-20261116.md)；本轮
  没有安装、改 ESP 或重启。

## 2026-11-14：本机只读复核与欠载审计入口

- **成立〔整机只读〕：**本次启动已运行 15 小时以上，`TGLRecoveryLive` 记录区全零，
  没有 2026-11-13 00:02 之后的新 `gpuRestart`；WindowServer 物理占用约 411–494 MiB，
  不是此前数 GiB 的增长形态。当前 Metal 文件 SHA 为 `25b6c72e…4faa`（0.4.3）。
  这只说明本窗口没有新故障，不是稳定性验收。
- **成立〔整机只读〕：**TGLDisplayProbe 1.0.1 已采样 53 万余 tick，五个原生欠载计数
  仍为 0；`MMIOAccessState=0`，完整 MMIO 仍不可读。
- **成立〔静态＋整机〕：**`ig=0x20` 启动中，原生 `hwEnableInterrupts` 会解除
  pipe A/B/C 的 `DE_PIPE_IMR` bit31，后续 IMR 更新只做单 bit 读改写；本次
  `kern.boottime` 为 2026-11-13 17:51:31，用户在 18:01:04、18:05:13 报告的闪屏
  都在该启动之后。这两个窗口内原生欠载计数与 bit31 ACK 均未增长，因此
  **pipe A 欠载从首要假设降级为基本排除**（详细链路见显示审查第 7 节）。
  这不覆盖不产生 bit31 的显示故障，也不覆盖尚未读到 IMR 的 B/C 直接状态。
- **成立〔整机只读〕：**下游二进制仍在每次 `updatePlane` 写 2 KiB `TGLScan2` 记录；
  空闲时约 12.8 次/秒，`TGLProgram1Count` 为 626,877。`a9aaf05` 的默认关闭只在
  本仓库源码中，未进入当前下游。对 699 对原生 `updatePlane` 前后记录的测量显示
  原生调用本身最长约 0.1 ms，未发现该函数内部停顿；这不能证明外层 2 KiB registry
  写入没有造成偶发 vblank 延迟。
- **成立〔静态＋CPU＋构建〕：**新增默认关闭的 `-wex-tgl-display-audit`。它只在原生
  显示寄存器写返回后、调用者仍持有显示 MMIO 的上下文中采样一次，读取
  `PIPESTATUS`、`DE_PIPE_ISR/IMR`、`BW_BUDDY`、`DCPR_2`、`DBUF_CTL`；100 ms 节流，
  不写寄存器，失败或全一读数不提交部分快照。结果通过现有 type-1 framebuffer
  user client 发布为 `TGLDisplayAudit`。这是只读观察，不是闪屏修复，也未安装。
  在 pipe A 欠载已降级后，它的主要价值是直接读取 B/C 状态与 IMR，以及核对
  `BW_BUDDY`/`DCPR_2`/DBUF 的当前值；优先级低于平面编程追踪。
- **成立〔静态〕：**按 Linux v6.12 复核寄存器：`abox_mask=GENMASK(2,1)`，
  `_PICK_EVEN` 对索引线性展开，因此 TGL 使用 `BW_BUDDY_CTL/PAGE_MASK` 的
  `0x45140/0x45144` 与 `0x45150/0x45154`；`DCPR_2=0x46434` 的 bit24–27；
  `DBUF_CTL_S1/S2=0x45008/0x44FE8`。与既有显示审查的偏移一致。
- **证据不足：**本机欠载是否存在、闪烁是否由欠载或 flip 时序造成，仍未回答。
  审计只有在包含当前下游 HDMI/时钟增强的构建实际部署后才能取得这些读数。

## 2026-11-16：UU 平面编程捕获与 async flip

- **成立〔整机只读〕：**`tools/tgl-plane-trace` 在 UU 远端画面期间采集 130.2 秒，
  511 次发布均成功，32,313 条窗口记录，`lost=0`，无环丢失。pipe A 主平面
  7,862 次 SURF 写入（60.39/s），只有 3 个不同 surface；复用深度直方图为
  4344/1923/1592/0/0，最小复用间隔 473 ns 来自同一帧的重复 arm 写。
- **成立〔整机只读〕：**用户按下的 23 个闪烁标记全部覆盖有效；每个标记窗口内
  `enable_toggles=0`、`pos_size_changes=0`、`buf_cfg_changes=0`，没有平面开关、
  尺寸或 DDB 重配。group 0 只有 `PIPE_MISC_A` 写入，无电源/DDB 变化。
  `bit31_ack_delta=0`，原生欠载 entry/pipeA 仍为 0。
- **成立〔整机只读〕：**本次 UU 窗口的 7,859 次 PLANE_CTL 写入中有 4,403 次
  async（bit9），其余 3,456 次 sync；同样的空闲基线 480 次 CTL 全部 sync。
  快速同 buffer 复用 43 次，均在完整 plane setup 附近，不是稳态浅复用。
  这排除了 overlay 平面、尺寸/位置变化、DDB 重配、观测环丢失和 pipe A 欠载，
  **async 地址更新成为当前最重要的剩余解释**。
- **成立〔整机只读对照〕：**同一工具在 Google Remote Desktop 画面下采集 58.7 秒，
  232 次发布、2,436 条记录、`lost=0`；主平面 1,218 次 CTL 写入中 **async=0**，
  1,218 次 SURF（20.76/s），没有人工闪烁标记。UU 与 GRD 在 async 使用上形成
  明确差异：4,403 次 vs 0 次。注意这不是严格单变量：UU 为 60.39 SURF/s 且伴随
  829 次完整 plane setup，GRD 为 20.76 SURF/s 且没有 setup。
- **成立〔静态〕：**framebuffer `115a4616…888e` 的
  `AppleIntelPlane::configurePlane`（`0x2198`）默认把 PLANE_CTL 设为
  `0x80000600`（async）；只有当 flip transaction 的 `+0x2C` bit0 置位，或
  controller/path 的两个特性字节同时置位时才改用 `0x80000400`（sync）。
  `syncPlaneUpdates`（`0x33ae`）只切换 bit3 并写回 CTL。（复审更正：bit3 是与
  `0x44500` DOUBLE_BUFFER_CTL 配套的 double-buffer-update-disable 允许位；`+0x2C` bit0
  是调用方每次事务传入的 sync 请求，即 `FlipTransactionParams+0x34`；async 事务在
  `armUpdate` 后忙等 flip-done；切换会触发完整 setup。见显示审查 7.6。）
  async 地址更新允许在扫描中途生效，因此画面上下来自不同缓冲，能产生
  局部、单帧、录屏难以复现的撕裂。
- **成立〔静态＋CPU＋构建〕：**新增默认关闭的 `-wex-tgl-no-async` 候选：
  在原生 PLANE_CTL 写之前清除 bit9，只把 async 地址更新改成正常 vblank
  锁存，保留 bit3 和其他所有位；计数器通过现有 type-1 客户端发布为
  `TGLNoAsyncFlip`。这是单变量候选，**未安装、未做硬件 A/B**，不能称为已修复。
- **证据不足：**标记是人工按键，窗口为 −2 s/+0.5 s，不能把某次闪烁精确归到
  某一次 async flip。GRD 对照已满足“无 async、无闪烁”，但应用、帧率和完整
  setup 次数同时不同；仍需要强制 sync 的 A/B 才能确认因果。若强制 sync 后
  仍闪，剩余方向是合成内容或扫描输出缓冲内容本身错误。

## 2026-11-13：`ig=0x20` 重启后验证

- **成立〔整机〕：**重启后实际带入 `ig=0x20`；TGLDisplayProbe 1.0.1 连续采样 120.57 秒，
  121 次均保持 donor 资格有效、读失败 0、写入 0。
- **成立〔整机〕：**RAM 中保存的原生 entry、pipe A/B/C、dispatch 计数均未增加；显示 ACK
  计数仍为 6 条开机清除写入，没有新的 bit31 ACK。期间恢复 calls/returns 和 gpuRestart 均为 0。
- **证据不足〔整机〕：**探针仍无法取得 display power-domain lease，`MMIOAccessState=0`，
  所以看不到 PIPESTATUS/PSR 等寄存器；计数不变不能排除显示欠载。
- **成立〔证据记录〕：**18:01:04、18:05:13 的“闪了”是人工消息接收时间，不是驱动自动捕获的
  闪烁时间。该轮完整采集窗口内没有新的人工闪烁时间戳，因此不能做闪烁与计数的时间相关性判断。

脱敏采集摘要见 [tgldisplayprobe-ig20-20261113.json](../validation/tgldisplayprobe-ig20-20261113.json)。



## 2026-11-13 17:35–17:46：探针启动验证与 UU 基线（历史窗口）

- **成立〔整机〕：**探针1.0.1实际加载，UUID与构建匹配；684.48秒、682个快照全部资格有效，
  读失败0、暂停0、Writes0。睡眠/唤醒尚未测试，完整MMIO仍不可用。
- **成立〔用户观察＋整机〕：**用户至少报告一次闪烁（17:36:37接收，非精确onset）。
  同窗原生欠载计数增量0、ACK6→6、恢复calls/returns0、无新gpuRestart。
- **不成立：**由计数0排除欠载。MMIO覆盖为0，所有tick均SkippedNoPowerLease；
  当前未开启原生中断报告，DC/PW/PCI skip比例不可测。不能套用“低skip、无计数→欠载排除”。
- **成立〔整机、限本窗口〕：**WindowServer physical footprint最后392.40MiB、峰值577.09MiB；
  剔除前120秒后斜率−3.03MiB/min，未见持续增长。CPU单核中位数WS26.84%、UU20.14%；
  SMC返回的CPU温度中位数51°C、范围44–70°C，thermal pressure均Nominal。部分SMC key不可用，温度只作估计。
- **成立〔批准＋磁盘部署〕：**在该历史窗口结束时，维护者单独同意仅追加`ig=0x20`，已配置并通过ocvalidate；
  随后已手动重启并完成18:07–18:09复核，不能把这一旧窗口的“待重启”状态当作当前状态。

[采样窗口与统计](../validation/tgldisplayprobe-postboot-20261113.json)；
[下一轮步骤与回退](Deployment.md#下一轮原生欠载报告-ig0x20已批准配置待重启)。

## 2026-11-13：TGLDisplayProbe 本机部署

- **成立〔静态＋CPU＋构建＋磁盘〕：**已配置1.0.1原生RAM计数探针，16项CPU case和采集器解析测试通过，
  311个系统导入全部解析，EFI校验通过；原配置可从维护者已使用过的UEFI Shell恢复。尚未重启。
- **不成立〔静态〕：**原探针通过PCI/DC/power-well瞬时检查就能安全轮询显示寄存器。
  缺少与原生电源切换共同的同步；本版去掉BAR映射和MMIO适配器，不能读取PIPESTATUS/PSR/水印快照。
- **成立〔代码＋CPU〕：**pause/stop和timer使用同一work-loop gate；唤醒延迟3秒；
  unavailable测量不再伪装成0。MMIO模型中采样空窗后的sticky不再计为刚发生的新事件，all-ones也不能生成WA写入。
- **不成立〔静态〕：**本机原生欠载计数没有增长就能排除欠载。native中断开启有`ig` bit4/5条件，
  当前没有该参数；本轮也未改中断屏蔽。
- **证据不足〔整机〕：**探针实际加载、睡眠恢复、闪烁关联或修复效果。
  当前版本只能推进原生计数观察；完整S1寄存器探针仍有明确的电源资格阻碍，不能进入S2。

见[审查](REVIEW.md#3e8d0d6-跟进tgldisplayprobe-准入审查与-ram-only-部署)、
[部署与回退](Deployment.md#tgldisplayprobe-101-本机部署)、[验证摘要](../validation/tgldisplayprobe-20261113.json)。

## 2026-11-13 16:15–16:20：显示 S0

- **成立〔整机只读〕：**31次按需发布均成功；维护者在窗口内确认UU打开时其它页面也局部闪。
  `TGLStreamErrorCount`为6→6；六条全是开机17.698秒的`0xFFFFFFFF`清除写入。
- **不成立〔源码＋整机〕：**把这6条当作6次硬件欠载。本轮没有新增含bit31的ACK，
  但未读IMR/PIPESTATUS，**证据不足**以排除欠载。
- **成立〔整机＋源码〕：**没有开启显示trace，`TGLScan2`仍平均每秒189.51条、峰值区间313.51条，
  每条2KiB registry数据。默认热路径开销确认存在；**证据不足**以宣布这是闪烁的原因。
- 内存SMBIOS报告DDR4、16+8GB；真实通道配置未核实，不选择BW_BUDDY写入值。
  framebuffer完整SHA匹配外部报告，原生计数器偏移也经独立静态核对。

详见 [S0复核](REVIEW.md#d852aa9-跟进显示-s0-已命中用户反馈窗口)；原始环包含内核地址，仅保留本机。

## 2026-11-13：db7b36e 跟进与 slow2

- **成立〔整机只读〕：**当前下游已发布 CCS alignment / IOSurface policy Ready。
  相隔 220.83 秒，alignment calls 从 20,407,729 增至 21,201,119，CCS_E / corrected
  始终为 0；`TGLIOSurfaceCCSAtStart=0`。这些是该 hook 的覆盖范围，不能证明全局无压缩。
  `TGLNoPOSH*` / `TGLGpuRec*` 缺失，记录 unavailable，不写成 0。
- **不成立〔静态〕：**发现 `PoshDisable` 字符串就能给 UU 设置同名环境变量。
  它来自 bundle 的 Development 字典；当前 MTL 的进程策略还会将值 0 提升为 1，
  抑制 POSH VS 设置。旧 MTL 也有相同路径，不能误记为 0.4.3 新增修复。
- **不成立〔静态 + CPU〕：**清 POSH flag 才使原生 free 跳过 +0xA0 释放。
  `0x7C5D8` 的 native free 在 flag 两种状态下都不释放 +0xA0；host scheduler cleanup
  是空函数。新增 CPU 回放记录了这个原生遗漏，不能将它标为已修好的内存问题。
- **不成立〔静态〕：**内核 no-POSH 会自动丢弃 POSH token 或消除 only-active wait 优化。
  token 分派 / wait 清空不读 context POSH flag；batch header bit20 会随 flag 清除。
  全部双流 GPU 语义及异步释放安全仍缺实机证据，不能据此解除 0.4.3 部署阻塞。
- **不成立〔静态〕：**beginReset false 能阻止恢复后的重提交。host 和 GuC 均忽略它；
  host 随后仍走 resetRing、resubmitStamp、endReset、submitExecList。现有 wrapper 也没有接住此错误。
- **成立〔手机视频〕：**slow2 的 3.700–3.733 秒，下沿露出的终端文字短暂被上方内容覆盖，
  3.767 秒恢复。是局部水平边缘变化；原视频导出为 30fps / 604 帧。
  **证据不足〔整机〕：**它与系统录屏的同一帧是否不同，及它是否排除了远端内容变化。
  原片与提取图仅保留本机，不上传桌面内容。

偏移、测试边界见 [REVIEW](REVIEW.md#db7b36e-跟进b1-与-a1a3)。
维护者已确认目标视频事件、单内屏仍闪，且不能同步录屏。后续采用 d852aa9 外部审查的 S0；
其余 [B2 实验](Deployment.md#b2用户确认后的短时分流) 未执行，不再等待内屏结果。

## 2026-11-13 后续：#109 内核候选已进入源码审查

维护者随后授权继续 #109、构建并推送自己的 main。0.4.3 的旧 MTL 匹配失败仍然有效；
本轮仅拆入内核候选，未移植旧 MTL / VA，也未修改实际 EFI 或已加载驱动。

- **成立〔静态〕：**本机 RCS init `0x84D39`、CCS init `0x4E386` 均把 reset domain
  设为 2，`0x43773..0x43778` 将其写入 GDRST。`0x437E7..0x4385B` 只恢复自身列表并回放自身引擎。
- **成立〔静态〕：**RCU_MODE 和四个 CCS 附加寄存器不在 RCS/CCS reset lists。
  需纠正宽泛说法：RCS FORCE_TO_NONPRIV **在 RCS 保存表里**，但不在 accelerator 的
  默认值表中；此前被兄弟复位破坏后，下一次自身恢复可能再次写回坏快照。
- **成立〔CPU〕：**修复 nomc 的“写入后报错导致部分补丁残留”；无法回退时显式 Unsafe，
  生产调用处阻止 accelerator admission。恢复原 written-count 逻辑后，相同测试在语义断言失败。
- **成立〔静态 + CPU〕：**修复 no-POSH 在布局不符时仍回报恢复成功；错误传回两个原生调用点，
  保留 native false 行为。去掉传播后，相同测试在语义断言失败。未证明完整调度器错误恢复正确。
- **部分成立〔静态 + CPU〕：**gpurec 的寄存器恢复机制有对应证据，helper 测试通过；
  完整 reset hook 的序列化、兄弟引擎活动中的安全性及真实硬件效果仍待审查。
- **证据不足〔整机〕：**POSH 是本机镜像双屏同步闪烁的根因、gpurec 能消除卡死、
  UU 与 Google Remote Desktop 的实际 codec/引擎对照。没有执行新的实机负载。

详细偏移、验证边界、构建指纹与下游合入请求草稿集中在 [REVIEW](REVIEW.md)。
以下“停在任务 1”的内容是较早一轮的历史结论，不代表本轮未构建。

## 2026-11-13 补充：#109 / #75 与当前部署的否定结论

**任务 1，部分成立〔静态〕。**核对 SaqibAlMalik 的
[`e0aff600`](https://github.com/SaqibAlMalik/WhateverXe/commit/e0aff60038de42520c078d833e0138a50cde2495)：
新增的 accelerator 字节/常量检查 33 项、固定符号 16 项在本机 `567511be…d496e` 上匹配；
旧 MTL `1e5e4f5b…53c6c` 的 43 字节窗口和隔离 VA `a972cdb7…a726d` 的 5 个窗口也匹配。
**当前 0.4.3 MTL `25b6c72e…c4faa` 不匹配**，原始 43 字节模式在整个新版文件中出现 0 次。
结论是“原始 donor 可对上，但不能直接套用到当前组合”，不是补丁已正确运行。
依照本轮“不匹配就停”的要求，任务 2–7 未执行，没有移植、构建、安装或实机诱发负载。
完整逐项表和校验范围见 [REVIEW](REVIEW.md#2026-11-13上游-109-准入核对任务-1)。

**优先风险，成立〔静态〕。**0.4.3 在 `0x2012` 比较 CB 私有 POSH 指针与所属队列
共享指针，非相等时跳至 `0x7ED89` delete。原生队列共享指针只被置空，无非空赋值路径；
所以 stock 队列非空私有块的释放条件与 #47 两字节释放实验相同。完整解释、
重启后观察与旧 bundle 回退步骤见 [Deployment](Deployment.md)。
这否定了“所有权比较足以证明 POSH 开启时安全”，没有证明本机现有闪屏就是这次修改造成。

此前遗漏的两条上游线索已纳入：

- [#109，SaqibAlMalik](https://github.com/b00t0x/WhateverXe/issues/109)：同为 i7-1165G7 / 9A49，
  报告恢复循环、WindowServer 内存增长与 watchdog。其 `kern_tgl_gpurec.hpp` 记录的
  `commandQueueStop → finishEvent → eventTimeout → checkForProgress` 与本机线程 111 相符。
  **部分成立〔外部整机报告 + 本机已有事故〕：**属于高度相关的恢复链线索；共享 GDRST
  破坏兄弟引擎状态、stamp 不 retire 及本机首次 hang 的完整因果链尚未独立核实。
  作者的五次恢复成功是其机器结果，不能转记成本机验证。
- [#75，labrouss](https://github.com/b00t0x/WhateverXe/issues/75)：9A49 上 VideoToolbox 相关负载
  出现 CCS hang / 重启循环；[Aqpcet 的 TGL-H35 对照](https://github.com/b00t0x/WhateverXe/issues/75#issuecomment-6742194654)
  区分了本地 H.264 正常与 HLS 触发。**部分成立〔外部整机报告〕：**支持优先调查视频呈现
  与跨引擎恢复，不能推出 UU 必用 CCS，或所有硬解都会失败。
  同帖 Alder Lake-P 的后续报告为 RCS hang，也不能挪作 TGL/CCS 证据。

**不成立〔源码〕：**直接接受 #109 的 stampfix 作为本仓库候选。
它在两次 NULL timeout、无 active context 时，将 returned 写成 submitted 再 signal；
未证明被丢弃工作已经完成。即使作者观察到客户端最终返回错误，该写法仍违反
本仓库禁止伪造 GPU 完成的约束。后续可继续审查独立 gpurec / nomc / no-posh，
但不得以“恢复到 idle”为由把该 stamp 写入伪装成正常完成。

建议下一轮先获准恢复旧 Metal 基线，再继续任务 2 的独立语义复核和任务 3 的属性来源调查。
这是明确的后续路径，尚无任何候选可以在本机安装或宣称解决卡死。

## 1. 内存持续增长

独立进程中，stock 驱动在 2000 个空命令缓冲后 malloc 使用量增加约 148.806 MiB，
与每次约 76 KiB 的私有 POSH 分配未释放相符。纹理和混合复制也有近似增长。
延迟释放原型抑制了这些短测的增长，详见 Validation；它只作用于测试进程。

实际 WindowServer 在同一启动中从退出 UU 后约 531 MB RSS，增长到约 1.7 GB、
2.4 GB；第二次 UU 远端画面复现后约 3.8 GB。RSS、footprint 和 malloc 使用量是不同指标。
此后 root `vmmap -summary` 记录 physical footprint 约 4.3 G、
MALLOC_LARGE resident / dirty 约 3.6 G，region count 52,217。
退出 UU 后 CPU 回落，但这些分配没有随客户端退出完全回收。

该汇总支持“真实合成进程内存持续增长”，**不能单独证明每个大分配都是 POSH**。
独立分配测试与真实进程之间仍需按分配来源建立更精确的对应。

后续受控 UU 复现中，同一 `top MEM` 口径的 WindowServer 从约 7,495MiB 增至 8,178MiB。
连接前 GUI 加载动画期间 CPU 已约 100% 单核，远程画面期间约 107–119%；
退出后回落。后续堆摘要发现 109,189 个 77,824 字节 non-object 分配，而仅有一个存活
MTLIGAccelCommandBuffer，另有一个仍被 CB 字段引用的相同尺寸 POSH 块。
尺寸分布与独立泄漏相符，但未启用分配栈记录，不能逐一给非对象块追溯分配来源。
RSS、top MEM、physical footprint 和 malloc 不同；不能把约 2GiB RSS 与约 8GiB footprint
直接相减，作为本次新增泄漏。

后续无 GPU 提交的原生四线程检查复现 active 计数错误；补齐队列缓存的实验还出现了
两个存活 CB 共享同一可变块。only-active 标志同时参与 POSH semaphore wait 的生成，
不能通过随意翻转标志修 free。该并发缺陷已保留为失败复现，候选禁止全局部署；
尚未证明它就是本机 BCS 卡死根因。详细边界见 `Concurrency.md`。

## 2. BCS 卡死与恢复失败

较早一次 panic 为 `submitToRing: Work queue failure detected`。
按对应 UUID 符号化后，路径包含 GL2D blit → submitSyncEvents → stamp → submitToRing。
因此不能只调查 Metal。

后续一次强制关机前，18:25:29–18:28:33 产生 16 份 GPU restart 报告：
9 份明确 BCS busy/hung，7 份是恢复期间 idle/disabled。首份 RCS idle、BCS hung；
较后记录的 BCS head / tail / start 没有继续前进。

| 时间 | 观察 |
| --- | --- |
| 18:25:23.832 | WindowServer synchronize timeout |
| 18:25:26.170 | checkGPUProgress hardware error |
| 18:25:29.330 | 恢复开始 |
| 18:25:29.682 | WindowServer 记录恢复 ready，经历约 8.57 秒；此后仍继续重复恢复 |
| 18:29:58 | 下一次系统启动 |

没有新增 panic 不代表没有卡死：强制断电未必留下 panic 文件。
CPU 侧看到全零的 ring bytes 也不能单独证明 use-after-free。
本项目的 BCS 改动是诊断补全，未修改提交、MMIO、完成语义或恢复算法。

18:25–18:28 的 9 份 BCS hung 报告均记录 IPEHR `0x0e009002`，对应 PPGTT polling/GTE
semaphore wait。报告没有保留足以可靠解码其等待目标的数据，不能选择“死锁”或“陈旧映射”
中的某一项作为确定根因。新增 `kern_tgl_hang_bcs_wait.hpp` 在原生失败上报时，
采集有界的 head 附近指令候选、上下文身份、软件 PTE 和等待值，全部 nofault 读取并重查。
未部署，不能称已取得新故障现场；细节见 `BCS.md`。

### 后续新增：计算任务后的恢复循环

同一天 22:58:08 前，新增生命周期候选的短时 GPU 探针返回成功。
22:59:46 起又出现真实 GPU restart，报告 Application 为系统 `mediaanalysisd`，
硬件 context ID 为 1019，报告的受阻引擎标为 CCS。报告中寄存器已是 idle / disabled，
不能由此确定最早失败的指令，也不能将系统进程名当作与之前候选完全无关的证明。

随后两个只准备做无提交对象检查的进程，在 `MTLCreateSystemDefaultDevice` 的
`IOAccelSharedCreate` / `IOAccelSharedSetupDirtyRing` 中阻塞，尚未安装最新候选。
系统 spindump 还记录 `IOServiceTerminateThread` 内的原生
`commandQueueStop → finishEvent → eventTimeout → checkForProgress` 等待链。
只终止本次诊断进程未解除已经进入的内核等待，未杀 WindowServer，未自动重启。

保留的首次 RCS STOP 前快照寄存器全零；detail 的 ownership guard 拒绝。
CSB intake 的错误字段没有报拒绝，但恢复计数继续增长，调用返回并不等于 GPU 工作恢复。
这些信息缩小了后续调查范围，不能把它们当成原始 BCS semaphore 目标已取得。

因此本轮长期验收明确未通过。新增私有 POSH 释放逻辑在此故障状态下无法完成 native
验证，真实 GPU 测试停止；进度和各源码阶段的边界见 `Abandonment.md`。

2026-11-13 的新 panic 与两份 watchdog 快照进一步证实：WindowServer 主线程
等待图形内核锁，持锁的 IOServiceTerminateThread 仍在上述清理 / 检查进度链中。
WindowServer 120 秒无 checkin、两次 induced crashes 后未退出，最终触发系统重启。
这确认了本次重启的直接机制，最初 GPU 不前进的原因仍未确定；详细时间口径与
证据见 [本次事故分析](Incident-20261113.md)，不要用新启动短时健康覆盖该失败。

## 3. UU 远端呈现触发闪屏

用户两次观察到：显示另一台电脑的远程画面后，屏幕下半部快速闪烁；
退出 UU 客户端后闪屏消失。后台远程服务保留。
第二次连接约数分钟后风扇加速，采样后退出客户端，没有为了复现继续运行。

UU sample 包含 Video Render、VideoToolbox、CVMetalTextureCache、Metal render encoder、
CAMetalLayer present；root WindowServer sample 包含 IOSurface / 纹理创建、
QuartzCore / SkyLight 与 AppleIntelTGLGraphicsMTLDriver 合成路径。

这些是触发范围证据，尚不能判定闪屏一定由 POSH、BCS、解码器或某一个同步点造成。

2026-11-13 用户新增对照：启动 UU 远程“必现”，Google Remote Desktop 未出现同类问题。
本轮未主动复跑；重复次数、客户端阶段、远端与视频设置尚未匹配，不能推断后者不使用GPU。
这组触发差异和后续对照设计已加入 [独立审查提示词](ExternalReview-20261113.md)。

VA bundle 已隔离，VideoToolbox 仍可能软解后用 GPU 呈现。
单帧截图没有捕获可识别的异常帧。UU 当前选择 60 帧，未找到公开的软解切换选项。

退出后的 19:05 短时样本 CPU idle 约 88–92%，GPU restart 总数仍为 40，
最新文件仍是 18:28:33；内存继续保留。此结果说明退出触发负载后压力下降，
**不是问题已经修复或不会再卡死的证明**。

## 4. VA 与运行组件

过去另有 VA 路径崩溃，相关 bundle 保持隔离，与 POSH 和 BCS 分开追踪。
官方图形包 v0.4.1 的 Tahoe accelerator SHA 与本机完全相同；
7 项 native replay 拒绝旧预期指纹，不能据此认定本机二进制被意外破坏。

现用下游 WEX README 将用户空间修复限定到 Sequoia。
Tahoe 上 boot-args 里出现泄漏参数，不构成该修复已应用的证据。

## 5. 其他日志的分级

同次巡检的近 10 分钟定向硬件 / 超时查询没有命中记录；新增 600 秒只读监听中，
recovery calls 与新增 GPU 报告均为 0。这只是当前窗口，不否定先前真实故障。

`MTLCompilerService` 的 XeCompilerAdapter sandbox deny 行需要结合实际返回与编译结果判断。
现用内核发布 `WhateverXeDataAccess=True`；继承源码的 wrapper 先调用原生策略，再对
固定路径作限定放行，原生 deny 日志本身不能证明最终访问失败。同一探针的运行时 shader
编译与像素检查通过，因此未采取关闭 sandbox 或重签系统服务的操作。

`EXC_GUARD` 中的 `tgl_hang_*` / `xelp_memory_layout` 是 CPU 测试进程名，不能按名字
解释为 GPU 硬件模块再次崩溃。Wi-Fi RSSI=0 的统计错误、Chrome 的 host_statistics64 参数
数量警告、taskgated 的 DetachedSignatures 查询失败分别保留，尚无与 BCS 卡死的因果证据。
这些行不作为删除系统数据库、关闭同步或停用工作软件的依据。

## 2026-11-16：上游集成与部署分组

**成立〔静态 / CPU / 本机构建〕：**G83 1.4.6 已合入本机维护线模板；实际机器 TF-only 与
无 VA 的图形升级候选已分开暂存并通过 ocvalidate。WhateverXe 官方当前 main 相对已集成
源码只新增发行说明。0.4.4 Metal / framebuffer 与本机现用文件相同，不能当作新增闪屏修复。
SyncFlip 初审1.0.1存在模式2缓存残留；后续1.0.2已修正并通过CPU回归、21处锚点及构建检查，
候选初审时尚未安装；后续安装、启动及短采集结果见下节。
睡眠组件收录但不启用，HDMI / 接电唤醒限制保留。
随后经维护者批准，TF-only 配置已写入活动EFI；唯一语义变化为启用现有读卡器，
同分区原配置备份与安装后 ocvalidate / 全文件差异核验通过，待手动重启与插卡验收。
TF-only阶段没有安装新 kext、替换 Library、恢复 VA 或重启；后续SyncFlip已安装，睡眠仍未启用。

完整正反结论、来源、精确SHA、候选范围和回退门槛见 [Integration-20261116.md](Integration-20261116.md)
及 [validation/integration-20261116.json](../validation/integration-20261116.json)。

## 2026-11-16：SyncFlip 1.0.2 与新一轮真实 GPU hang

- **成立〔静态 / CPU / 本机构建〕：**模式2改为仅在原生最终提交包取值期间临时清 async 位，
  返回前恢复缓存；模式切换等活动事务返回后才准入，内核不等待。8组逻辑、9组trace、
  真实SDK ABI回归通过，21处framebuffer锚点相符；持久清位变异被新测试拒绝。
- **成立〔历史整机日志〕：**09:58与11:03两次故障的最初报告均指向WindowServer/RCS。
  第二次随后出现Windows App/CCS同一上下文的反复报告：完成stamp未前进，末份提交值仍增加。
  11:03:30–11:04:45内有3次Begin/End、4次Skipped、1次Deferred；End不等于硬件已恢复。
- **部分成立〔用户对照〕：**两次卡死时UU与Windows App同时打开；维护者反馈Windows App单独、
  Google RD单独似乎正常。因此优先区分UU单独触发与并发触发，不能按报告归属把Windows App当起因。
- **证据不足〔根因 / 整机修复〕：**现有证据未证明首次RCS hang由async、POSH或共享复位域造成。
  也未确认这两次发生watchdog panic，维护者报告的是强制重启。故障发生时SyncFlip未安装；
  后续虽已获批写入EFI，尚未启动验证，不能声称已修闪屏或卡死。

候选SHA、验证边界、采样窗口与应用对照见
[聚合记录](../validation/syncflip-102-20261116.json)；原始报告留在本机local。

**成立〔磁盘部署，非启动验收〕：**维护者确认Shell回退方案后，1.0.2已安装，默认模式0，
待手动重启。169个既有EFI文件中仅config变化，原配置备份及插件SHA匹配，
安装后ocvalidate通过；其余图形组件与无线不变。见[安装记录](../validation/syncflip-install-20261116.json)。

**后续成立〔整机启动 / 请求写入〕：**11:54维护者手动重启后，1.0.2为routed/armed，
组件指纹及加载UUID匹配。桌面冒烟后，UU约60秒/段的0→1→0得到SURF前async/sync
2497/506、0/2850、2439/425，均无丢失、缺口或未知CTL；事务转换及回退真实生效。
共享240秒健康窗口无恢复调用或新增GPU报告，halt专用监控不可用。
第一轮症状观察被撤回，不能参与疗效统计。重采0→1→0每段约60秒，SURF前async/sync
2350/1300、0/3826、377/911；用户观察为至少3次、未看到、不确定，后有模式0段外闪烁。
**部分成立〔短时整机 / 用户观察〕：**候选有初步信号，但回切段SURF/s约21，前两段约61–64，
缺少同负载明确复现；300秒健康窗口无恢复调用或新增GPU报告。疗效、卡死修复和长时稳定仍证据不足。
该轮结束时保持模式0，未把实验模式设成默认。见[启动与短测](../validation/syncflip-postboot-20261116.json)。

### 12:31起：持续事务同步，推进日常使用候选

- **成立〔整机请求写入〕：**15秒原生基线SURF前async/sync为688/152；
  随后持续模式1，299.75秒内为0/19,437。两段均无丢失、缺口、未知CTL或发布失败。
  包围同步trace的314.95秒计数窗口转换10,748个请求，17,390次事务中32次≥16ms
  （0.184%），累计最大17.064ms；它们不是端到端显示延迟或硬件锁存的证明。
- **部分成立〔整机 / 用户观察〕：**维护者在模式1期间反馈“暂时没看到”原闪烁，
  支持继续保留该候选；未逐次记录整个5分钟，症状计数为未知，不能补成0或新算Poisson。
- **成立〔短窗健康〕：**12:31:29–12:37:50的39个保存快照中，恢复调用、返回及新增GPU报告均0，
  报告监控连续可读；halt专用监控不可用。匹配的系统日志事件为0。
  结束时快照CPU空闲81.18%、CPU die 60℃；交互负载在变，不能归因于同步模式。
- **证据不足〔卡死修复 / 长时稳定〕：**维护者临时打开后关闭Windows App，
  此轮不是严格UU单独或并发卡死验收。同步呈现不改变RCS/CCS复位或完成stamp。
  当前运行时保持模式1，开机默认0；密集采集已停止，未更换WEX或改变镜像。

详见同一[聚合记录](../validation/syncflip-postboot-20261116.json)的`UU_continuous_sync`。

### 后续13:57–14:18：停止观察与持久模式1

- **成立〔本机用户观察〕：**维护者认为事务同步消除了此前观察到的UU闪屏，要求停止观察、
  固化模式1。没有整个窗口的准确事件数，仍记null；不增加Poisson显著性结论。
- **成立〔整机短窗〕：**健康采样1274.7秒、128份保存快照，恢复调用／返回、新GPU报告均0，
  报告监测连续可读；halt专用监控不可用。RCS／CCS／BCS分别新增166,498／11,331／66,538个
  CSB状态事件，error=0、retry/reset增量0。这不是逐客户端完成stamp，也不是无挂起保证。
- **成立〔整机计数〕：**13:57:20–14:17:52的42次状态读取均为模式1；
  29,310次flip中转换10,836次，38次调用≥16ms（0.130%），累计最大17.117ms。
  窗口不同于健康采样，没有重做plane-trace；既有SURF前CTL证据单独保留。
- **成立〔负载范围〕：**全机平均CPU空闲86.11%，CPU die 41–51℃，风扇RPM不可用。
  WindowServer footprint为463→485MiB，范围424–686MiB，OLS +5.204MiB/min；
  有升降，不能认定无泄漏。Windows App进程也存在，远端活动未确认；不是严格UU-only或固定60fps。
- **证据不足〔扫描／卡死根因〕：**原生RAM欠载计数终值为0；探针无MMIO power lease，
  不能排除全部扫描问题。同步呈现没有改变RCS／CCS恢复逻辑，当前无错误不能证明已修复卡死。
- **成立〔磁盘配置〕：**活动EFI仅追加`tglsyncmode=1`并备份，ocvalidate通过；
  当前运行时1，下次请求1但未重启验收。外部采集进程已停止，保留原工作布局和组件。

完整组件指纹、分层结论与回退见[固化聚合](../validation/syncflip-persist-mode1-20261116.json)
和[部署说明](Deployment.md#1420停止观察固化本设备事务同步模式1)。
