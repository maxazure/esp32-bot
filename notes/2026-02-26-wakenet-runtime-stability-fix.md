# 2026-02-26 Wake Runtime Stability Fix

## 问题现象
- 固件烧录成功后，设备上电约 1.2 秒进入唤醒任务，马上崩溃并重启循环。
- 串口反复出现：
  - `Guru Meditation Error: ... (Cache error)`
  - `MMU entry fault error`
- 崩溃发生在日志：
  - `Wake-word task running, chunk=512, esp_sr=ON, lilywarp=OFF`
  之后。

## 根因分析
- `wake_word_task` 任务栈大小为 `8192`。
- 代码中将 `lilywarp_engine_t lilywarp_engine;` 放在任务栈上。
- `lilywarp_engine_t` 包含大数组（样本 FIFO、特征缓存、DTW 缓冲），总大小超过 8KB，导致任务栈溢出并触发随机内存/缓存异常。

## 修复方案
1. 将 LilyWarp 引擎实例从栈改为堆分配：
   - 使用 `heap_caps_malloc(sizeof(lilywarp_engine_t), MALLOC_CAP_INTERNAL)`。
   - 初始化失败/早退路径增加 `free()` 释放。
2. 唤醒任务栈从 `8192` 提升到 `12288`，给后续扩展预留余量。
3. 维持原有功能逻辑不变（WakeNet + 屏幕自动熄屏 + 串口命令控制）。

## 验证结果
- 构建：`idf.py -B build_make build` 成功。
- 烧录：多次重试后成功写入 bootloader / partition / ota / srmodels / app，哈希校验通过。
- 运行验证（在线串口监控）：
  - 启动后不再出现 panic/reboot 循环。
  - 心跳日志持续正常（`Running...` 每 5 秒）。
  - 串口 `off` / `on` 可控制屏幕。
  - 屏幕在唤醒后空闲约 30 秒自动熄屏：`Screen OFF (idle timeout 30s)`。

## 经验总结
- 在 ESP32 上，任务栈中放置大结构体很容易触发隐蔽崩溃（常表现为 cache/MMU fault，而不是直接提示 stack overflow）。
- 对于包含大数组的算法状态（KWS/特征缓存/DTW 缓冲），应优先使用堆分配，并在失败路径完整释放。
- 调试串口崩溃时要保证 ELF 与实际烧录产物匹配（本次用 `build_make/esp32-bot.elf`）。
