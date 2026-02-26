# 2026-02-26 自研唤醒词引擎（hilily）开发记录

## 目标
- 在保留现有工程能力的前提下，实现一套非 WakeNet 的唤醒词引擎。
- 目标词仍为 `hilily`。
- 提供后续可训练流程（录音 -> 生成模型文件 -> 编译烧录）。
- 完成严格测试。

## 本次实现
- 新增 `main/custom_kws_engine.h` 与 `main/custom_kws_engine.c`：
  - 流式处理（16k PCM）；
  - VAD（起止语音判定）；
  - 特征提取（能量、过零率、多频带 Goertzel）；
  - DTW 模板匹配（含时长惩罚和对角带约束）；
  - 输出唤醒分数。
- 新增 `main/custom_kws_model.h` 与 `main/custom_kws_model_hilily.c`：
  - 当前是占位模型（未训练模板），用于先接通流程；
  - 训练后可由脚本直接生成替换。
- 在 `main/main.c` 中接入：
  - 与原 `esp-sr` 引擎并行；
  - 若自研模型未训练，串口会明确提示；
  - 若模型可用，检测到会触发 `register_activity` 唤醒屏幕。
- 更新 `main/CMakeLists.txt`：
  - 将新引擎和模型源文件纳入编译。
- 新增训练脚本 `tools/train_hilily_template.py`：
  - 读取正样本/负样本 WAV；
  - 提取同构特征并生成模板；
  - 自动估计阈值；
  - 生成 `main/custom_kws_model_hilily.c`。
- 新增严格测试 `tests/custom_kws_engine_test.c`：
  - 召回率测试；
  - 误触发测试；
  - 分块输入一致性测试。

## 遇到的问题与解决
1. IDF 环境报错（Python 3.14 venv 缺失）
- 现象：`idf.py` 不可用或 export 失败。
- 处理：切换到 `idf6.1_py3.12_env` 并重新 `source export.sh`。

2. 编译报错：`NULL` 未定义
- 现象：`custom_kws_model_hilily.c` 使用 `NULL` 报错。
- 处理：增加 `#include <stddef.h>`。

3. 严格测试初期“召回/误触发”不平衡
- 现象：阈值策略偏保守或偏激进，导致召回或 FAR 不稳定。
- 处理：在 DTW 中增加时长惩罚与对角约束；并将测试阈值选择改为基于训练分布平衡误检/漏检。

## 当前测试结果
- 主机端严格测试通过（见 `tests/custom_kws_engine_test.c` 输出）。
- ESP-IDF 全量编译通过（`idf.py -B build_make build` 成功）。

## 经验
- 自研模板引擎在“未使用真实录音训练”时，误触发通常偏高；必须尽快替换为真实 `hilily` 数据训练出的模板。
- 训练脚本和固件特征提取公式必须保持一致，否则线上分数阈值会漂移。
- 先让链路跑通（采集、训练、生成模型、编译、烧录），再做阈值和数据集迭代，效率最高。
