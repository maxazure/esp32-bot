# 2026-02-26 烧录复测与运行异常记录

## 任务
- 按用户要求复测烧录流程。

## 结果
- 串口识别正常：`/dev/cu.wchusbserial1130`、`/dev/tty.wchusbserial1130`。
- 直接 `idf.py flash` 初次失败（未进入下载模式，连接报文异常）。
- 通过重试烧录脚本 + 手动 `BOOT + RST`，第 7 次烧录成功：
  - bootloader / partition / ota_data / srmodels / app 全部写入并校验通过。

## 现场监控结论
- 新固件已启动并加载到：
  - `Wake engine: wakenet='wn9_hilili_tts', words=1, chunk=512, strict=OFF`
- 但启动后出现持续重启：
  - `Guru Meditation Error: Cache error / MMU entry fault`
  - 出现在 `Wake-word task running...` 后不久。

## 判断
- 烧录链路本身已恢复并可用。
- 当前阻塞是运行时崩溃，不是烧录失败。

## 下一步建议
- 对 `wake_word_task` 做最小化回退验证（先禁用 LilyWarp 与 WakeNet 分别排查）。
- 对最近改动的 WakeNet 检测阈值/clean 调用路径做二分定位。
