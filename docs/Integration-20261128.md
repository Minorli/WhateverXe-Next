# G83 图形整合与 11 月 28 日复核

11 月 30 日[启动核验与后续源码更正](Issue249-20261130.md)已单独记录；以下保留 11 月 28 日基线。

官方 WhateverXe 0.8.6（30f66045）与 0.8.4 上经过本机观察的 v7（ddf2c12）合并在本仓库的 [g83/0.8.6-v7](https://github.com/Minorli/WhateverXe-Next/commit/7d12d24b5b2fbd4c3f05f51ebc3fccd914f61e8c)。该提交是本机版本的完整源码，包括 noccs、CSB 同上下文完成、CDCLK 和按需复位恢复。11 月 28 日的 main 快照（8867de9）在 driver/G83 保存了这个提交的完整源码。driver/WhateverXe 保留其他尚在研究的改动。可在源码目录运行以下命令。

```sh
cd driver/G83
python3 tools/test.py
python3 tools/build.py --release --sdk /path/to/MacKernelSDK --lilu /path/to/Lilu.kext
```

[官方 0.8.6](https://github.com/b00t0x/WhateverXe/releases/tag/0.8.6) 改进内屏 eDP 恢复、DP 训练和视频中断重试。[#166](https://github.com/b00t0x/WhateverXe/issues/166) 报告其他机型的 dock 热插拔改善，双屏睡眠仍可失败。[#203](https://github.com/b00t0x/WhateverXe/issues/203) 的社区 S0ix/CSB 恢复实验针对深度睡眠。[#239](https://github.com/b00t0x/WhateverXe/issues/239) 提供关闭 CCS 后仍可能出现纯 RCS 挂起和复位无进展的线索。[#213](https://github.com/b00t0x/WhateverXe/issues/213) 涉及本机 v7 完成事件。[G83 EFI 1.5.0](https://github.com/xiananliu/g83-11gen-hackintosh-tahoe-efi/releases/tag/1.5.0) 的下游 0.8.5 内屏速率表改动和 S0ix 睡眠配置单独跟踪。

从 11 月 25 日 11:44 至 11 月 28 日 17:49，同一系统启动及 WindowServer 进程持续约 78 小时。逐小时采集覆盖 11 月 25 日 11:48:38 至次日 00:21:30，共 4,332 个快照，恢复调用和返回均为零，无新 GPU 报告，窗口内实际 UU / Windows App 入站分别约 928 / 94 MiB。原始时段外的进程样本已排除。GPU 自然负载窗口通过。长达 69 小时 28 分的连续熄屏期间缺少等强度的前台负载。复位恢复路径尚无触发记录。11 月 25 日 12:19 的 Jetsam 原因是 knowledgeconstructiond 超出进程内存上限。15:17 的 WindowServer CPU 资源报告约 176 秒平均 51%，系统记录未采取操作。系统保留日志查询匹配挂起、复位和 DP 链路风暴事件为零。11 月 28 日 17:48 唤醒仍有 0.840 秒外屏热插拔间隔，FB1 从唤醒到重新上线约 4.26 秒，画面实际稳定时间缺测。

0.8.6 联合树经 225 项 CPU 测试、1 项源码检查和 13 项本机二进制回放通过。54 项原生回放不接受本机输入，原版 0.8.6 对同一组输入产生相同的 54 项失败。另 11 项缺输入。视频中断回放另用受支持的 Big Sur 输入通过。RELEASE 通过启动栈预算检查。签名可执行 SHA-256 为 dcde3335365f239f79f2a84cc36cf5329059e667c0aea6bf94aec5574026a076，UUID 为 FD3E8A0C-1CA8-386D-8F0B-D22FB47924EA。启动结果和后续验收另记。
