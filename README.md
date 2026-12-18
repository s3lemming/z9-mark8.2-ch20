# Z 9 mark8.2 · 普通 CH20 RAW 预拍摄

[![Source checks](https://github.com/s3lemming/z9-mark8.2-ch20/actions/workflows/check.yml/badge.svg)](https://github.com/s3lemming/z9-mark8.2-ch20/actions/workflows/check.yml)

半按快门时缓存普通 CH20 的 RAW 请求，全按时保留时间窗内的有效历史，接着继续连拍。这里公开的是 5.67 第一代联合构建使用的 **P181-k 预拍模块**，包括 C、AArch64 汇编、链接脚本、构建校验和合成测试。可以在没有相机和固件文件的 Linux 主机上复现模块字节。

Independent, source-only research on RAW pre-capture in ordinary CH20. The host tests and cross-build run without a camera or a firmware image. This repository cannot produce an installable update.

## 使用条件与指示

| 项目 | 本方案的条件 |
|---|---|
| 释放模式 | 普通高速连拍 CH，20 张/秒 |
| 对焦 | AF-C，a1 选“释放”，实际生效值也须匹配 |
| 连拍限制 | d2 不限制 |
| 图像品质 | 单独 RAW。回归覆盖高效率、高效率★和无损压缩 |
| 预拍时间 | d4 选 0.3、0.5 或 1 秒，对应最多 6、10 或 20 张历史请求 |

半按后，绿标表示已有符合条件的缓存。**第一张可用就能亮绿**，无须等满 d4。想要较长的历史，应在动作发生前提前半按并保持。刚半按便全按、快速复按或上一轮仍在写卡时，可用历史可能很短，甚至为空。关闭 d4 或条件不符时，不启动这条预拍路径。模块不会替用户改动 a1、d2 或 d4。

## 从源码验证

在 Ubuntu 24.04 上，从仓库根目录执行以下命令。使用 Python 3.9 或更新版本、宿主 C11 编译器和 GNU AArch64 交叉工具链。

```sh
sudo apt-get update
sudo apt-get install -y python3 gcc gcc-aarch64-linux-gnu binutils-aarch64-linux-gnu
python3 -B tools/check_public.py
python3 -B tests/run.py
python3 -B tools/build.py
```

第一步校验检出文件，第二步用合成数据测试共享头文件中的判定函数，最后一步在临时目录编译、链接并比较长度及 SHA-256。参考工具为 GCC 13.3.0 与 binutils 2.42。其他编译器版本可能生成不同字节，构建器会报告差异并返回失败。默认不保留输出。

| 目标 | 字节 | SHA-256 |
|---|---:|---|
| P181-k 链接后的 CH20 模块 | 21,608 | `2fc9962cc3342599fb88460c28e67c3a6f160a8704f210290802ee11684d515d` |

## 阅读顺序

- [周期控制与异常回退](docs/design.zh-CN.md)解释复按时的等待、取消、取帧、写入和停流隔离。
- [验证记录与已知限制](docs/validation.zh-CN.md)列出 5.67 四例回归、一次快速复按的首帧追踪、原版对照和实机反馈。
- [策略](firmware/ch20_policy.h)与[时间窗](firmware/native_window.h)适合先读，再看[按键与写入路径](firmware/ch_precapture.c)和[指示状态](firmware/ch_precapture_icon.inc)。
- [文件清单](public-files.json)记录每个发布文件的长度和摘要，清单自身除外。

## 集成范围

本模块依赖特定地址、内存布局和宿主回调，无法独立在机身运行。5.67 的开发底座为 mark3 5.62，联合包另含按需声音和 mark12，不含 mark10。仓库只收录 CH20，未附固件、整包生成器、模型权重、私有测试输入或实拍素材。勿将模块直接写入设备。

相关项目有 [mark3 RAW](https://github.com/s3lemming/z9-mark3-raw) 和 [mark2](https://github.com/s3lemming/z9-firmware-patch)。运行上述命令不需要克隆它们。

本项目由社区独立研究，与 Nikon 无隶属或背书关系。项目自编代码和文档依 [GPL-3.0-or-later](LICENSE) 发布，适用范围见 [NOTICE](NOTICE)。
