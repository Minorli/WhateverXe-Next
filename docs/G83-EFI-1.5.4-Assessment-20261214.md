# G83 EFI 1.5.4 单项评估（2026-12-14）

上游 1.5.4 发布于 2026-12-13。本文逐项判断哪些对我们有用，哪些不适用。
结论前置：**只有 SimpleHDA 一个候选值得评估，其余全部不适用或不该动。**

## 变更清单与判断

| 项目 | 上游改动 | 我们的判断 |
|---|---|---|
| S0ix 睡眠参数（`-s0ixecfilter`、`s0ixecignore=11,`） | 过滤 `_Q11` 电量 EC 事件，减少暗唤醒 | ❌ 我们未启用 S0ixStandby，无对应栈 |
| S0ixStandby 0.9.2 | 睡眠栈更新 | ❌ 同上 |
| DeepIdleInputWake 1.1.1（新增） | Deep Idle 下从内建键盘/触摸板唤醒 | ❌ 依赖 S0ixStandby，不适用 |
| ForbiddenItlwm → 0.7.0-beta.4 / BTLEAdvFixup 0.9.13 | beta.4 修了蓝牙关开后 `bluetoothd` 重启（#153）、`-btleadvirklist` 下用公共地址重连的鼠标键盘不再被忽略（#156，AX201 实测） | ⚠️ **技术上与我们的 AX201 相关，但不能换**：其企业 802.1X（#69）仍未修，公司网是刚需。见下"如果要试" |
| WhateverXe → 0.8.7 | 同步 | ❌ 上游 #287/#312 是 0.8.7 回归报告，本机无收益 |
| **SimpleHDA 1.0.2 → 1.0.3** | 新增 `shdaid=X`（兼容/优先于 `alcid`）、`-shdavd` 通用后端直驱 HDA 控制器 | ⭐ **唯一候选**，见下 |
| RealtekCardReader 继续启用 | TF 卡槽 | ✅ 我们已启用（`RealtekCardReader-098` + `RealtekCardReaderFriend-105`），无需动作 |

## SimpleHDA 1.0.3 评估

**本机现状**（2026-12-14 实查）：

- SimpleHDA **1.0.2**，`alcid=11`
- 默认输出「内建输出」、默认输入「内建麦克风」
- `AppleHDA` 未加载（0 个），说明 SimpleHDA 走的是自己的恢复路径
- 音频工作正常

**1.0.3 带来的**：`shdaid=X` 与现有 `alcid`/DeviceProperties/SSDT 的 `layout-id` 互通，
可在不改引导参数的情况下试不同 layout；`-shdavd` 提供内置通用后端。

**判断**：我们的音频**当前没有故障**。1.0.3 是功能增强而非修复，风险是"在正常工作的东西上换驱动"。
**除非你想试别的 layout，否则不建议动。**

**若要试**（低风险，可回退）：保留现有 `SimpleHDA-102.kext` 于 ESP，只替换 kext 与
`Kernel → Add` 的 BundlePath，不改 boot-args；失败时换回 1.0.2 即可，不进系统卷。

## 蓝牙键盘与 beta.4：一个需要你决定的问题

你的新键盘（NuPhy Air60 V2）之前识别不稳，后来发现是旧改键程序的干扰、已解决。
beta.4 修的 #153/#156 是**另一类**问题（关开蓝牙后 `bluetoothd` 重启、公共地址重连被忽略）。

**所以：现在没有证据表明 beta.4 能改善你的键盘**——问题已经解决了。加上企业 Wi-Fi 的硬约束，
**我的建议是不动**。

## 结论

1. **不升级整体 EFI**——没有一项是修复我们正在经历的故障。
2. **SimpleHDA 1.0.3 是唯一候选**，但当前音频无故障，属"为增强而承担风险"，不推荐主动换。
3. **ForbiddenItlwm beta.4 技术上相关但不能换**，卡在企业 802.1X。
4. TF 卡读卡器我们已经在用，无需动作。
