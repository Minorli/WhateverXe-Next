# 研究产物状态

| 产物 | 状态 |
| --- | --- |
| `0001-bcs-pending-capture.patch` | 诊断增强；CPU 测试与 RELEASE 构建通过，未部署实机；不是卡死修复 |
| `0003-reset-restore.patch` | 复位后重编启动期寄存器（PRM Vol14；#163 恢复失败链）候选 `-wex-reset-restore`：干净启动黄金快照 + 每次成功复位后单次回放（RCS FORCE_TO_NONPRIV/RCU_MODE/GSYNC/LNCFCMOCS），全一读拒绝、逐写回读校验；CPU 224/224；基于 0.8.4+noccs 分支，**未部署**，需真实复位验证 |
| `0004-cdclk-repair.patch` | CDCLK 修复候选（`-wex-cdclk-sanitize`，与部署 boot-args 同名）：复刻本机下游 0.8.1 二进制已验证的实现（读 CDCLK_CTL/DPLL0，未接受频点则 disable+set 重锁，再委托原生 probe）；锚点 0x6C516/0x6C3BC/0x6BDA0 对部署 framebuffer 实测命中；CPU 224/224；**未部署** |
| `0005-same-context-completion.patch` | CSB12 同上下文完成事件分类修复（panic #213 / r82 event3）：`classify()` 新增 SameContextComplete → 分发 donor BSF(0) 同一路径；依据 = i915 非提升完成语义 + donor 反汇编。**两轮 codex 审查后准入判定**（`SameContextAdmit` 五态谓词，CPU 全测）：raw=0 保持 r103 致命；端口索引先于槽地址计算验证（>1 即 `invalid-port`，防 Apple 函数越界）；旧端口第二槽非空即 `pending-second-item`（防清双槽丢工作）；第一项为空即 `no-subject`；第一项 context+0x7c 必须等于事件命名上下文（`context-mismatch` 含不可读链）——r113 契约默认致命。detail 1–4 同上下文保持致命；CPU 224/224；构建 `b3ab411b…`（UUID `5D0E0BA1-…`，含 noccs/reset-restore/cdclk 候选） |
| `0002-gen12lp-noccs.patch` | 针对上游 #163 的 RCS/CCS 并行挂起修复候选（`-wex-noccs`）；基于上游 0.8.4，CPU 222/222 通过，26.7.3 accelerator 锚点 0x94AC6 实测命中；构建指纹 `6426bc3e…`。**已落盘并启动验收**：加载 UUID `3B597D2C-…`，`TGLCCSMultiContextDisableReady=Yes`，启动日志 “Multi-Context (Compute Command Streamer) Disabled!”、无 “Enabled.”；长期验收未完成 |
| 旧 `src/POSHDeferred.mm` | 已删除；历史见 `fd1a78a`。未覆盖的释放语义与隐式 GL 混合加载会干扰原版对照，不再维护 |
| `XePOSHFix-v0.1.0.cpp` / Info.plist | **退役，禁止安装**；unconditional-free 生命周期安全性不足，不纳入构建 |

历史实验保留用于审查失败方案，不包含 Apple 原始代码页、可安装 kext 或自动部署入口。
