# main/lilywarp 模块说明

该目录是 `LilyWarp` 引擎源码区。

- `lilywarp_engine.h/.c`：流式唤醒引擎核心实现
- `lilywarp_model.h`：模型结构与全局模型声明
- `lilywarp_model_hilily.c`：当前 `hilily` 模型文件（训练脚本会覆盖）

训练脚本位于：
- `tools/lilywarp/train_lilywarp_hilily.py`
