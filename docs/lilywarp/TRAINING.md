# LilyWarp 训练指南（hilily）

本指南用于把你录制的 `hilily` 音频训练成 LilyWarp 可直接编译的模型文件。

## 1. 数据准备

- `positive`：只包含唤醒词 `hilily`。
- `negative`：不包含唤醒词（环境音、闲聊、其他词）。
- 格式建议：`wav`（16-bit PCM，单声道优先，脚本会自动重采样到 16k）。

最小建议：
- 正样本至少 `30` 条（脚本最低只要求 3 条，但不建议）。
- 负样本至少 `100` 条。

采集建议：
- 多人、多距离（30cm/60cm/100cm）、多角度。
- 环境覆盖：安静房间、风扇噪声、轻度音乐背景。
- 同一人不同语速、不同音量，避免模板过拟合。

## 2. 数据目录

示例：

```text
data/hilily/positive/*.wav
data/hilily/negative/*.wav
```

## 3. 训练命令

在项目根目录执行：

```bash
python3 tools/lilywarp/train_lilywarp_hilily.py \
  --positive-dir data/hilily/positive \
  --negative-dir data/hilily/negative \
  --output-c main/lilywarp/lilywarp_model_hilily.c \
  --report notes/hilily_train_report.json
```

输出结果：
- 覆盖生成 `main/lilywarp/lilywarp_model_hilily.c`
- 生成训练报告 `notes/hilily_train_report.json`

## 4. 编译验证

```bash
idf.py -B build_make build
```

如果模型未生效，串口会看到：
- `LilyWarp model missing or invalid ...`

模型生效后会看到：
- `LilyWarp engine enabled for 'hilily'`

## 5. 烧录与现场调试

```bash
idf.py -p /dev/cu.wchusbserial1130 flash monitor
```

关注日志：
- 检测成功：`LilyWarp detected 'hilily' (score=...)`
- 若误触发偏高：增加负样本并重训。
- 若漏检偏高：增加正样本（弱音量/远距离）并重训。

## 6. 调参入口

你可以直接在生成的 `main/lilywarp/lilywarp_model_hilily.c` 中调：
- `detect_threshold`：越低越敏感（召回高，误触发也可能高）
- `vad_on_db` / `vad_off_db`：语音起止门限
- `min_utt_frames` / `max_utt_frames`：唤醒词时长范围

推荐策略：
1. 先重训数据，再调阈值。  
2. 每次只改一个参数。  
3. 用固定测试集比对 `召回率 / 误触发率`。
