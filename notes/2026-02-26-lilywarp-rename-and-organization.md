# 2026-02-26 LilyWarp 命名与目录整理记录

## 本次目标
- 将自研唤醒引擎正式命名为 `LilyWarp`。
- 按模块分目录整理代码、训练脚本和测试。
- 写清楚训练说明与落地流程。

## 主要改动

### 1) 命名统一
- 类型与函数从 `custom_kws_*` 统一重命名为 `lilywarp_*`。
- 宏从 `CUSTOM_KWS_*` 统一重命名为 `LILYWARP_*`。
- 模型符号改为 `g_lilywarp_hilily_model`。
- 运行日志统一显示 `LilyWarp`。

### 2) 目录整理
- 引擎源码：`main/lilywarp/`
  - `lilywarp_engine.h/.c`
  - `lilywarp_model.h`
  - `lilywarp_model_hilily.c`
  - `README.md`
- 训练脚本：`tools/lilywarp/train_lilywarp_hilily.py`
- 严格测试：`tests/lilywarp/lilywarp_engine_test.c`
- 文档：`docs/lilywarp/README.md` 与 `docs/lilywarp/TRAINING.md`

### 3) 工程接入
- `main/main.c` 已改为引用 `lilywarp` 目录头文件并调用 LilyWarp API。
- `main/CMakeLists.txt` 已改为编译 `lilywarp/` 下源文件。

## 遇到的问题与处理
1. 批量重命名后 include 路径可能失配
- 处理：统一改为 `#include "lilywarp/..."` 路径形式，避免头文件搜索歧义。

2. 训练脚本路径迁移后文档命令易不一致
- 处理：脚本、模型注释、主程序日志、文档命令全部同步到 `tools/lilywarp/train_lilywarp_hilily.py`。

## 验证结果
- 主机端严格测试通过：
  - `tests/lilywarp/lilywarp_engine_test.c` 输出 `PASS`
- 固件全量构建通过：
  - `idf.py -B build_make build` 成功

## 经验
- 引擎重构时优先做“命名统一 + 目录归位 + 文档同步”，能显著降低后续训练与迭代的沟通成本。
- 训练脚本路径变更后，必须同步更新代码中的提示日志，否则现场调试会浪费时间。
