# Z 9 mark8.2 · 普通 CH20 RAW 预拍摄

[![Source checks](https://github.com/s3lemming/z9-mark8.2-ch20/actions/workflows/check.yml/badge.svg)](https://github.com/s3lemming/z9-mark8.2-ch20/actions/workflows/check.yml)

半按快门或按住 AF-ON 时缓存普通 CH20 的 RAW 请求，全按快门时保留时间窗内的有效历史，接着继续连拍。当前源码对应 **5.67 第四代 R21** 的 CH20 模块。可以在没有相机和固件文件的 Linux 主机上复现四个代码段。

**研究版本，暂不建议用于关键拍摄。** 第一代曾收到慢写后复按失去响应的实机反馈。最新反馈称 AF-ON 和慢卡暂时正常，未回读装机版本。R21 的慢卡模拟仍有停流案例，详见[验证记录](docs/validation.zh-CN.md)。

Independent, source-only research on RAW pre-capture in ordinary CH20. The host tests and cross-build run without a camera or a firmware image. This repository cannot produce an installable update.

## R21 改动

相比[首次公开的 P181-k](https://github.com/s3lemming/z9-mark8.2-ch20/commit/0da7d4d10f6e5760dc09e426ce290e0fb59f9389)，R21 主要调整了三个环节。

- **启动预拍。** 机背和竖拍 AF-ON 均可启动缓存。按住 AF-ON 再半按快门，松开其中一个仍能保持预拍。保存照片仍需全按快门。
- **慢卡连拍。** d4 一秒、单 RAW 下，符合条件的后拍请求可提前向原生服务取号。待写表保留每份请求所属的连拍组，减少对预拍槽位的占用。
- **松手与复按。** 半按和全按两种松开顺序共用释放检查。旧组尚在写入时按代次处理迟到的计数，下一次按压要等原生资源交还。关闭 d4 且没有待交接任务时，快门直接走原生路径。

## 使用条件与指示

| 项目 | 本方案的条件 |
|---|---|
| 释放模式 | 普通高速连拍 CH，20 张/秒 |
| 对焦 | AF-C，a1 选“释放”，实际生效值也须匹配 |
| 连拍限制 | d2 不限制 |
| 图像品质 | 单独 RAW。R21 慢卡整机对照使用高效率★ |
| 预拍时间 | d4 选 0.3、0.5 或 1 秒，对应最多 6、10 或 20 张历史请求 |

绿标表示已有符合条件的缓存。**第一张可用就能亮绿**，无须等满 d4。想要较长的历史，应提前半按快门或按住 AF-ON。刚启动便全按、快速复按或上一轮仍在写卡时，可用历史可能很短，甚至为空。关闭 d4 或条件不符时，不启动这条预拍路径。模块不会替用户改动 a1、d2 或 d4。

## 从源码验证

在 Ubuntu 24.04 上，从仓库根目录执行以下命令。使用 Python 3.9 或更新版本、宿主 C11 编译器和 GNU AArch64 交叉工具链。

```sh
sudo apt-get update
sudo apt-get install -y python3 gcc gcc-aarch64-linux-gnu binutils-aarch64-linux-gnu
python3 -B tools/check_public.py
python3 -B tests/run.py
python3 -B tools/build.py
```

三条 Python 命令依次校验文件清单、运行合成测试、交叉编译并比较每段的长度及 SHA-256。AF-ON 的六个入口从本次链接的 CH20 符号表解析。参考工具为 GCC 13.3.0 与 binutils 2.42。其他编译器版本可能生成不同字节，构建器会报告差异并返回失败。

| 目标 | 字节 | SHA-256 |
|---|---:|---|
| CH20 主段 | 21,600 | `b2bfa1863e3fcb96b8292116ddb7f50e39005c2387efca2953cace00d1f44236` |
| 慢写与资源交还 | 4,444 | `aa118875b295d31a5862703266116685af3c02b02e3d591a15d5323136236b98` |
| 后拍 | 1,872 | `f1ecfdae38927be1bf816c1a4161e47a68d17a79046eba6c6f5549c3baab8f08` |
| AF-ON | 924 | `97e53e49cdeed2d3518bed64a6a3669813c1b048dab3f53c8bc2e7c0382f6bdf` |

四段在联合构建中分开布局。主段末尾另有两条 NOP，共 8 字节，未计入上表。默认只校验，不保留文件。`tools/build.py --output` 仅导出主段，不包含其他三段或填充。

## 阅读顺序

- [周期控制与异常回退](docs/design.zh-CN.md)解释复按时的等待、取消、取帧、写入和停流隔离。
- [验证记录与已知限制](docs/validation.zh-CN.md)区分同号构建、原厂对照、模拟器修订和实机反馈。
- [AF-ON 与快门交接](firmware/afon.c)和[计数逻辑](firmware/ch_precapture_counter.h)分别对应[触点测试](tests/test_afon.c)和[策略与计数测试](tests/test_ch20.c)。
- [策略](firmware/ch20_policy.h)与[时间窗](firmware/native_window.h)适合先读，再看[按键与写入路径](firmware/ch_precapture.c)和[指示状态](firmware/ch_precapture_icon.inc)。
- [文件清单](public-files.json)记录每个发布文件的长度和摘要，清单自身除外。

## 集成范围

本模块依赖特定地址、内存布局和宿主回调，无法独立在机身运行。5.67 的开发底座为 mark3 5.62，联合包另含按需声音和 mark12，不含 mark10。仓库只收录 CH20，未附固件、整包生成器、模型权重、私有测试输入或实拍素材。勿将模块直接写入设备。

相关项目有 [mark3 RAW](https://github.com/s3lemming/z9-mark3-raw) 和 [mark2](https://github.com/s3lemming/z9-firmware-patch)。运行上述命令不需要克隆它们。

本项目由社区独立研究，与 Nikon 无隶属或背书关系。项目自编代码和文档依 [GPL-3.0-or-later](LICENSE) 发布，适用范围见 [NOTICE](NOTICE)。
