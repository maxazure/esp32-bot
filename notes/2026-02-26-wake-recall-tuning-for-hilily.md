# 2026-02-26 唤醒成功率优化（Hi Lily / Hi lili 连读）

## 问题
- 用户反馈在连读场景（`Hi Lily`、`Hi lili`）下经常无法唤醒。
- 主要表现为：无明显停顿时漏唤醒更明显。

## 分析
- 现有逻辑优先使用 `MultiNet` 进行唤醒词检测，`WakeNet` 仅在缺失 `MultiNet` 时兜底。
- 对于连读唤醒词，`WakeNet` 模型（`wn9_hilili_tts`）通常比命令词识别路径更稳。

## 修改
文件：`main/main.c`

1. 调整引擎优先级
- 改为优先初始化 `WakeNet`，只有 `WakeNet` 不可用时才回退 `MultiNet`。

2. 调整 WakeNet 灵敏度
- 初始化后对所有 wake word index 调用 `set_det_threshold(..., 0.60f, index)`。
- 单词数为 1 时关闭严格词名匹配（`strict_match=false`），避免词名文本差异导致漏判。

3. MultiNet 回退路径轻调
- 回退到 `MultiNet` 时将阈值从 `0.2` 调整为 `0.15`，提高召回。
- 补充近似命令词别名。

4. 检测后清状态
- `WakeNet` 检测成功后调用 `clean()`，避免状态残留影响下一次检测。

## 验证
- `idf.py -B build_make build` 全量构建通过。
- 生成新固件：`build_make/esp32-bot.bin`。

## 当前阻塞
- 本机当前无串口设备：`/dev/cu.wchusbserial*`、`/dev/tty.wchusbserial*` 不存在。
- 需设备重新连接后执行烧录与现场验证。

## 经验
- 连读唤醒词场景应优先用专门唤醒模型路径（WakeNet）而不是命令词路径（MultiNet）。
- 对单唤醒词模型可放宽词名字符串校验，重点依赖模型本身判定，可显著减少“文本匹配漏判”。
