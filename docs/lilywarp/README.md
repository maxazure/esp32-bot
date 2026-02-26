# LilyWarp 引擎说明

`LilyWarp`（`LilyWarp Wake Engine`）是 HiLily 项目中的自研离线唤醒引擎。  
核心方法：`VAD + 频带特征 + DTW 模板匹配`。

## 目录结构

```text
main/lilywarp/
  lilywarp_engine.h          # 引擎接口与数据结构
  lilywarp_engine.c          # 引擎实现（流式检测）
  lilywarp_model.h           # 模型声明
  lilywarp_model_hilily.c    # hilily 模型（训练后会被脚本更新）

tools/lilywarp/
  train_lilywarp_hilily.py   # 训练脚本（WAV -> C 模型）

tests/lilywarp/
  lilywarp_engine_test.c     # 严格测试（召回/误检/分块一致性）

docs/lilywarp/
  README.md                  # 当前文档
  TRAINING.md                # 训练与落地步骤
```

## 运行模式

- 在 [`main/main.c`](/Users/maxazure/projects/esp32-bot/main/main.c) 中，`LilyWarp` 与现有 `WakeNet` 并行工作。
- `LilyWarp` 检测到 `hilily` 后会触发 `register_activity("lilywarp")`，保持当前屏幕唤醒逻辑不变。

## 快速检查

1. 主机端严格测试：
```bash
cc -std=c11 -Wall -Wextra -Werror -Imain \
  tests/lilywarp/lilywarp_engine_test.c \
  main/lilywarp/lilywarp_engine.c -lm \
  -o /tmp/lilywarp_engine_test && /tmp/lilywarp_engine_test
```

2. 固件编译：
```bash
idf.py -B build_make build
```

训练步骤请看 [`TRAINING.md`](/Users/maxazure/projects/esp32-bot/docs/lilywarp/TRAINING.md)。
