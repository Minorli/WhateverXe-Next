# 研究产物状态

2026-11-30 更正：归档补丁 `0003-reset-restore.patch` 使用了错误的寄存器步长，不应作为新构建的输入。请用 [driver/G83 的更正及其验证](../docs/Issue249-20261130.md)。以下为历史记录。

| 产物 | 状态 |
| --- | --- |
| `0001-bcs-pending-capture.patch` | 诊断增强；CPU 测试与 RELEASE 构建通过，未部署实机；不是卡死修复 |
| `0003-reset-restore.patch` | 复位后重编启动期寄存器（PRM Vol14；#163 恢复失败链）候选 `-wex-reset-restore`：干净启动黄金快照 + 每次成功复位后单次回放（RCS FORCE_TO_NONPRIV/RCU_MODE/GSYNC/LNCFCMOCS），全一读拒绝、逐写回读校验；CPU 224/224；基于 0.8.4+noccs 分支，**未部署**，需真实复位验证 |
| `0004-cdclk-repair.patch` | CDCLK 修复候选（`-wex-cdclk-sanitize`，与部署 boot-args 同名）：复刻本机下游 0.8.1 二进制已验证的实现（读 CDCLK_CTL/DPLL0，未接受频点则 disable+set 重锁，再委托原生 probe）；锚点 0x6C516/0x6C3BC/0x6BDA0 对部署 framebuffer 实测命中；CPU 224/224；**未部署** |
| `0005-same-context-completion.patch` | CSB12 同上下文完成事件分类修复（panic #213 / r82 event3）。**第三轮审查后改为原生完成路径**：同上下文 detail-0 → `Kind::ElementComplete` → `csbProcessElementSwitch`。donor 反汇编证据：ElementSwitch 尾部 3c7c0–3c81a 把 `item+0x10` 写入退休游标 `scheduler[0xAA0+idx*8]+0x4000` 且**同组内** `item1→item0`（不切端口）——正是 codex 要求的“恰好退休一次”；IdleToActive 的切组清双槽路径被放弃（回放证明后置状态与硬件报告不符）。既有的 r93 守卫（active>1/第二项为空即致命）覆盖先决条件；WEX 不再做自定义指针遍历。raw=0 保持 r103 致命；同上下文 detail 1–4 保持致命。第四轮修正：校验器只核第一项，同上下文完成时**被提升的第二项**也要核对目标上下文（`sameContextPromotionMatches`，mismatch/不可读链致命），普通 away≠to 不变；验收 = 10→10/[A10,B11] 拒绝、10→11/[A10,B11] 通过。第五轮修正：第二项两处读取改 `tglVM.nofault` 并分别检查成功（不可读=受控致命而非访存故障）；检查仅在 r93 之后且第一槽非空时执行（保留原生 cold.1/cold.2 优先级）；r93 原因串拆分为 `invalid-active-port`/`second-item-null`（fatal 只打印 entry[0]/entry[1]，扩 words 无效）。第六轮修正：历史记录器 `tglHostBanks` 先于准入守卫裸解引用同一条指针链——改为逐跳 `tglVM.nofault` + 长度/地址域检查，失败保留既有 "unavailable" 哨兵（诊断值，不参与准入）；codex 更正记录：第一项 ID 错+第二项坏时先报第二项错误、未进原生 cold.2（两种情况均零退休）。CPU 224/224；已签可执行 SHA `45800bfb…`（清单 `d8928185…`），UUID `F87DA340-…`（含 noccs/reset-restore/cdclk 候选） |
| `0002-gen12lp-noccs.patch` | 针对上游 #163 的 RCS/CCS 并行挂起修复候选（`-wex-noccs`）；基于上游 0.8.4，CPU 222/222 通过，26.7.3 accelerator 锚点 0x94AC6 实测命中；构建指纹 `6426bc3e…`。**已落盘并启动验收**：加载 UUID `3B597D2C-…`，`TGLCCSMultiContextDisableReady=Yes`，启动日志 “Multi-Context (Compute Command Streamer) Disabled!”、无 “Enabled.”；长期验收未完成 |
| 旧 `src/POSHDeferred.mm` | 已删除；历史见 `fd1a78a`。未覆盖的释放语义与隐式 GL 混合加载会干扰原版对照，不再维护 |
| `XePOSHFix-v0.1.0.cpp` / Info.plist | **退役，禁止安装**；unconditional-free 生命周期安全性不足，不纳入构建 |

历史实验保留用于审查失败方案，不包含 Apple 原始代码页、可安装 kext 或自动部署入口。
