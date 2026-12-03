# G83 当前部署基线（2026-11-30 核验）

## 2026-12-03 更新（v10.x 系列与外部审查合并版）

- 当前活动 kext 将随下一次重启更新为 **v10.5+（`2F1F2EC9-70DC-3DCE-8665-6160326DDD22`，SHA 前缀 `20cfc8a7312eb4c5ee71e96d`，
  源码提交 `06d3a52`）**= v10.3 + 外部审查修复（全宽返回值、拥有者未知拒绝、判定串行化与写前复核、
  复位关联、参考差值界 1..2、审计原因、锚点强化、采集键、生产逻辑测试）+ 第三轮审查：B/C 分类计数与 60s 写后回读（回退证据）、BCS 信号量只读诊断、安装块拆函数（DEBUG 首次通过）
  + **拆除站点字节校验**
  （安装期校验 E8 调用/位移目标/理由立即数；本机 16.0.32 实测三站点 PASS）。之后的复审提交
  （`a27fcf2`/`e2f9166`，变异测试与 static_assert）不改变二进制行为。
  部署前的活动版本为 v10.3（`9310EA88`），**ESP 回退点为 v10.3 `9310EA88`**（v10.2 已从 ESP 删除）。
- 外部审查结论（PR #1、文档 §12）：**B 类风暴规则在现证据下不应视为可上线**；拆除豁免（C 类）保留；
  新增 `-wex-no-orphan-storm` 仅关闭 B 类规则。维护者决定：在本机受控验证（观察器信号：
  `TGLOrphanObserveReady`、`slotSeen` 地址、完成戳是否被再次执行）后再定去留。
- 另启用 `-wex-display-trace`（显示链路纳秒追踪，采集工具已保存 `TGLTime*` 等键）。
- 历史更正：79 次复位风暴为 12-01 18:08→18:19；12-01 14:03 约 24 次并自行收敛。

本机已启动 0.8.6 + v7（驱动源码 `7d12d24`），模式 1 已路由。随后单独部署复位寄存器步长更正，清单对应自有 EFI 主线 `f9fe0b5` 的 190 个公开文件。10:50:28 启动后核对了新 UUID `822420D7…`、同步模式 1、原生 CCS 禁用和一份有效的启动快照，未触发恢复；S0ixStandby 0.5.19 未启用。见 [#249 与启动核验](../../docs/Issue249-20261130.md)。

这里保存本机活动EFI的脱敏config与完整文件指纹；完整EFI位于
`Minorli/g83-11gen-hackintosh-tahoe-efi`，准确提交由`efi-manifest.json`的
`full_EFI_commit`固定。与该提交中的`EFI/OC/config.plist`逐字节相同。
本仓库不再复制一套完整EFI，避免显卡研究与整机集成各自漂移。

## 2026-11-16 组合（历史）

- 下游WEX0.8.1 DEBUG（内部0.8.0），保留本机HDMI/背光增强与TGLProgram记录器。
- TGLSyncFlip1.0.2，当前routed/armed/mode1；启动参数含
  `-tglsync tglsyncmode=1`，写入默认1后的下一次启动待核验。
- TGLDisplayProbe1.0.1，仅原生RAM计数；VA仍隔离。
- AX201企业认证修订保持；TF驱动已绑定、待插卡验收。
- S0ix睡眠、WEX0.8.2及新的Graphics0.4.4未部署。

模式1改善了维护者此前观察到的UU闪屏；没有完整逐次计数。
RCS/CCS卡死未证明修复，不能把保存本机配置当作稳定性验收。
系统accelerator、framebuffer与Metal只提供SHA，不包含Apple二进制。

## 2026-11-16 脱敏与校验（历史）

仅MLB、SystemSerialNumber、SystemUUID为空，ROM为6字节零；其余配置解析结果与活动EFI
一致。所有公开非config文件SHA与只读活动EFI一致，清单共167个文件。
两仓库config均通过ocvalidate1.0.8，44个启用条目可解析。同步前后活动EFI整树不变，
本轮没有安装、改写活动配置或重启。Unix执行位不参与FAT源文件内容SHA对照。

不能直接用空身份config覆盖私人EFI。部署与回退先读G83提交中的
`docs/Current-EFI.md`、`profiles/tglsyncflip-mode1/README.md`与本仓库
[长期维护流程](../../docs/Maintenance.md)。本机曾进入UEFI Shell，但没有已验证的独立备用EFI。
私人配置备份与原始资料只存本机，不公开。
