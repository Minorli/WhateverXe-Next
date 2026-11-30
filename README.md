# WhateverXe-Next

截至 2026-11-30，本机运行官方 0.8.6 + G83 v7，已核对启动后模式 1 与 CCS 禁用。main 的 `driver/G83` 的复位寄存器步长更正已写入 EFI，等待维护者重启后核验；睡眠更新仅进自有 EFI 的候选目录。见 [#249、本机证据与候选验证](docs/Issue249-20261130.md)。以下保留此前版本的记录。

**Intel Xe graphics compatibility and stability research for macOS.**

面向 Tiger Lake / Iris Xe 的独立维护项目，围绕命令缓冲生命周期、GPU 队列、
内存增长和呈现稳定性推进可审查的驱动改进。基于 WhateverXe，保留来源和许可，
目标是形成能够独立审查、回归并回送上游的改动。

**状态：实验开发。TGLSyncFlip 模式1在本机使用中消除了此前观察到的 UU 闪屏，
维护者已选择持久启用；RCS／CCS 卡死仍未证明修复，没有通用稳定发行版。**
2026-11-16 已停止观察，活动 EFI 仅追加 `tglsyncmode=1`，保留现用1.0.2插件及
`-tglsync`。当前运行模式1；下次启动默认值已落盘，尚待维护者手动启动核验。
本机观察、组件指纹和回退见[固化记录](validation/syncflip-persist-mode1-20261116.json)。
新增默认关闭的实机只读显示审计（`-wex-tgl-display-audit`），可在原生显示写路径
读取 PIPESTATUS、BW_BUDDY、DCPR_2 与 DBUF 状态；它只补齐欠载证据，尚未部署。
2026-11-16 的 UU 捕获显示主平面全程使用 async flip，而空闲基线和 Google Remote
Desktop 对照均为 sync 且无闪烁；新增的默认关闭 `-wex-tgl-no-async` 只把主平面
地址更新强制为 vblank 同步锁存，尚未安装或完成硬件 A/B，不能称为闪屏修复。
同日旧 0.8.0 kext 上又出现两次 RCS→CCS 显示卡死；仓库中的 0.8.2 尚未写入实际
ESP，详见 [Incident-20261116](docs/Incident-20261116.md)。
本仓库 `driver/WhateverXe` 的内核候选尚未部署；已部署的是独立 TGLSyncFlip 插件。
本地短测通过不能作为系统稳定性承诺。
原生并发计数缺陷已有进程内原子修复并通过有界对照；队列缓存的跨提交生命周期与
整机故障仍未验收，当前禁止全局部署。历史并发失败证据完整保留。
后续又复现同队列弃用后的计数缺口；新生命周期候选尚未完成验证，
计算任务之后出现的实机恢复循环已保留为失败证据，详见[弃用与验证边界](docs/Abandonment.md)。

2026-11-13 已采用官方 Graphics 0.4.3 的 Metal 所有权修正，完成两组进程内原版/新版
对照并替换本机 Metal 文件。重启后已确认 WindowServer 与 UU 都加载新版；
短窗口内未重现原先的大幅内存增长，但用户仍观察到 Dock 和 UU 下半部闪屏。
后续同步呈现的闪屏改善与卡死故障分开记录。核对 #109 发现：stock 队列下，0.4.3 对非空私有 POSH
块的释放条件与旧两字节实验相同，而本机内核 POSH 仍开启；当前组合列为部署阻塞，
已提供[旧 bundle 回退步骤](docs/Deployment.md)，本轮未回退。
#109 的旧 MTL 锚点不匹配新版，该路径继续拒绝。后续已同步上游 0.8.2，
拆入默认关闭的 no-POSH / nomc / gpurec 内核候选，并修正失败回退与错误传播。
CPU 默认套件 224 项通过，本机精确 accelerator 的 no-POSH 守卫检查通过，
DEBUG / RELEASE 构建完成；没有安装，尚不能替换机器特定下游。
见[候选审查](docs/REVIEW.md)和[可复制审查提示词](review/2026-11-13/issue109-review-prompt.txt)。

`main` 是持续迭代主线，已整合此前研究分支。历史事故审查包固定在自己的提交，
当前状态以本页与验证记录为准；实验源码合入主线不等于已经部署到本机。

## 当前内容

| 目录 | 内容与验证边界 |
| --- | --- |
| `driver/WhateverXe` | 固定上游源码基线、失败现场采集与边界修正；CPU 回归与整机验证分别记录 |
| `src` | 原子计数、弃用生命周期、POSH 队列缓存候选；仅在诊断进程研究 |
| `tests` | CPU 生命周期验证，以及 Metal / GL 的有界正确性与内存对照探针 |
| `tools` | 有时限、只读 IORegistry / GPU 重启报告监测器；采集数据必须留在本地 |
| `docs` | 问题证据、设计、验证记录、来源与审查入口 |
| `research` | 可回送上游的源码差异，以及明确退役的旧实验记录 |

首个研究平台是 i7-1165G7、Iris Xe 96EU、物理 `8086:9A49 rev01`、
macOS Tahoe 26.7.3 / Darwin 25.6.0。这里的硬件记录不是对全部 Xe 平台的支持承诺。
G83 的 EFI 与整机设置在[独立集成仓库](https://github.com/Minorli/g83-11gen-hackintosh-tahoe-efi)维护。
当前脱敏配置、完整EFI指纹和固定提交入口见[本机基线](deployments/g83-current/README.md)；
后续上游跟踪、两仓库整合和本机部署遵循[长期维护流程](docs/Maintenance.md)。

## 阅读与审查

- [2026-11-13 源码深审进展](docs/DeepReview-20261113.md)：已证实的代码缺陷、下游 HDMI／时钟差异、测试汇总修正和未完成的因果验证。
- [多引擎停止前观察](docs/HaltObservation-20261113.md)：新增有界 CPU 记录、POSH 消费者链与尚未部署的验证边界。
- [2026-11-13 独立审查包](review/2026-11-13/README.md)：最新异常重启、脱敏关键日志、推送清单与可直接交给外部审查者的详细提示词。
- [审查入口](docs/REVIEW.md)：建议阅读顺序、关键疑点及部署阻塞项，适合人工或 Claude 等代码审查。
- [问题证据](docs/Findings.md)：内存、BCS 卡死、远程呈现闪屏与 VA 故障分别记录。
- [POSH 生命周期设计](docs/POSH.md)：所有权、CPU / GPU 完成、已知风险和未覆盖路径。
- [验证记录](docs/Validation.md)：CPU / mock、真实 GPU 短测、构建及整机验收边界。
- [构建与来源](docs/Provenance.md)：固定源码提交、依赖、二进制指纹与许可。
- [部署与回退门槛](docs/Deployment.md)：何时才允许进入整机验证。

## 本地构建

在有 Xcode Command Line Tools 的 macOS 上：

```sh
make all
make cpu-test
```

`make all` 只构建只读采集工具。`make cpu-test` 运行参数边界、原子指令和监测解析测试，
不安装驱动、不重启、不访问其他进程。图形探针会向真实 GPU 提交工作，
用 `make gpu-probes` 单独构建。在出现闪屏、卡死或恢复失败的机器上应先保存现场并阅读部署门槛。
旧 deferred 释放原型及其专用模型已删除；GL/Metal 混合探针使用原生生命周期。

只读采集示例：

```sh
./build/tgl-capture local/capture 60
```

允许 1–3600 秒，目录权限 0700、快照 0600；内容可能包含内存地址及客户数据，
不要上传原始快照。没有可读报告目录或没有自定义诊断属性，不代表 GPU 一定正常。

内核组件按 [固定来源与构建说明](docs/Provenance.md)构建。
`driver/WhateverXe/README.md` 是继承源码自己的使用说明，不表示本项目已验收相同支持范围。

## 贡献与许可

请提交最小复现、精确版本、脱敏结果及明确的验收层级。
不得以抑制 panic、伪造 GPU 完成或降低驱动指纹检查来制造“通过”。
通用改动优先拆成上游可审查的独立变更；未公开的下游修改不会被假设已经包含在源码中。

自有 `src/`、根 `tests/`、`tools/` 与文档采用 [MIT](LICENSE)；
继承的 WhateverXe 源码保留 [BSD-3-Clause](driver/WhateverXe/LICENSE.txt)。
独立TGLSyncFlip与TGLDisplayProbe插件采用各目录随附的BSD-3-Clause许可。
第三方代码、固件及商标属于各自权利人，详见 [NOTICE](NOTICE.md)。
