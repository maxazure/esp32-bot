# ESP32 设备信息文档

## 硬件信息

### USB 连接信息
| 属性 | 值 |
|------|-----|
| USB 设备名称 | USB Serial |
| Vendor ID | 0x1A86 (南京沁恒 WCH) |
| Product ID | 0x7523 (CH340K) |
| bDeviceClass | 255 (Vendor Specific) |
| USB 位置 | @01130000 (USB 2.1 Hub) |
| USB 转串口芯片 | WCH CH340K |

### 目标芯片
| 属性 | 值 |
|------|-----|
| 芯片型号 | ESP32-S3-N16R8 |
| CPU 频率 | 240 MHz (双核) |
| Flash 大小 | 16 MB (QIO 模式) |
| PSRAM | 8 MB (OPI/OCT 模式, 80MHz) |
| 品牌 | 征辰科技 (zhengchengkeji) |

### 显示屏 (征辰科技 1.54" TFT)
| 属性 | 值 |
|------|-----|
| 显示屏类型 | TFT LCD |
| 驱动芯片 | ST7789 |
| 尺寸 | 1.54 英寸 |
| 接口规格 | 10pin FPC |
| 分辨率 | 240 × 240 |
| 色彩深度 | 16 bpp (RGB565) |
| 接口总线 | SPI (SPI3_HOST) |
| SPI 时钟 | 80 MHz |
| SPI 模式 | Mode 3 |
| MOSI (SDA) 引脚 | GPIO 41 |
| SCLK (SCL) 引脚 | GPIO 42 |
| CS 引脚 | GPIO 21 |
| DC 引脚 | GPIO 40 |
| RST 引脚 | GPIO 45 |
| 背光 (BLK) 引脚 | GPIO 20 |
| 颜色反转 | 是 (invert_color = true) |

### GPIO 引脚分配 (征辰科技 zhengchen-1.54tft-wifi)
| 功能 | GPIO |
|------|------|
| LCD MOSI (SDA) | GPIO 41 |
| LCD SCLK (SCL) | GPIO 42 |
| LCD CS | GPIO 21 |
| LCD DC | GPIO 40 |
| LCD RST | GPIO 45 |
| LCD 背光 (BLK) | GPIO 20 |
| Boot 按钮 | GPIO 0 |
| I2S SPK DOUT | GPIO 7 |
| I2S SPK BCLK | GPIO 15 |
| I2S SPK LRCK | GPIO 16 |

---

## 软件环境

### ESP-IDF
| 属性 | 值 |
|------|-----|
| 版本 | v6.1-dev (基于 esp-idf-v6.1) |
| 安装路径 | `/Users/maxazure/projects/esp32-xiaozhi/esp-idf` |
| Python 环境 | `/Users/maxazure/.espressif/python_env/idf6.1_py3.12_env` |
| 工具链路径 | `~/.espressif/tools/` |
| esptool 版本 | v5.2.dev1 |
| 活跃 Python | Python 3.12 (需指定，系统默认为 3.14) |

### 工具链组件
| 工具 | 路径 |
|------|------|
| xtensa-esp-elf | `~/.espressif/tools/xtensa-esp-elf/` |
| riscv32-esp-elf | `~/.espressif/tools/riscv32-esp-elf/` |
| esp32ulp-elf | `~/.espressif/tools/esp32ulp-elf/` |
| openocd-esp32 | `~/.espressif/tools/openocd-esp32/` |
| esp-rom-elfs | `~/.espressif/tools/esp-rom-elfs/` |

### macOS 驱动
| 驱动 | 状态 |
|------|------|
| WCH CH34x USB 串口驱动 | 已安装 (wch-ch34x-usb-serial-driver via Homebrew) |
| 串口设备路径 | 重启后应出现 `/dev/cu.wchusbserial*` |

---

## 参考项目

### 小智 ESP32 (xiaozhi-esp32)
| 属性 | 值 |
|------|-----|
| 项目路径 | `/Users/maxazure/projects/esp32-xiaozhi/xiaozhi-esp32` |
| 版本 | v2.2.3 |
| GUI 框架 | LVGL 9.4.0 |
| LCD 桥接 | esp_lvgl_port 2.7.0 |
| 参考板型 | zhengchen-1.54tft-wifi (ST7789 TFT) |

---

## 成功烧录记录 (2026-02-26)

### 烧录结果
- **状态**: ✅ 成功
- **固件**: esp32-bot Hello World (ST7789 TFT)
- **芯片确认**: ESP32-S3 (QFN56) revision v0.2, 8MB PSRAM (AP_3v3), Wi-Fi + BT 5 (LE)
- **MAC 地址**: dc:b4:d9:24:3e:f0
- **晶振频率**: 40MHz

### 屏幕显示效果
| 元素 | 颜色 | 位置 |
|------|------|------|
| 背景 | 深蓝色 (0x000F) | 全屏 |
| 装饰线 | 青色 (CYAN) | 上方 y=30, 下方 y=190 |
| "Hello" | 黄色 (YELLOW) | 居中, y=55, 3倍字体 |
| "World!" | 绿色 (GREEN) | 居中, y=100, 3倍字体 |
| "ESP32-S3 Bot" | 白色 (WHITE) | 居中, y=145, 1倍字体 |
| "ST7789 240x240" | 浅蓝色 (CYAN) | 居中, y=165, 1倍字体 |
| "zhengcheng tech" | 深灰色 (DARK_GRAY) | 居中, y=205, 1倍字体 |

### 串口日志确认
```
I (xxxx) hello-world: Running... 5 sec
I (xxxx) hello-world: Running... 10 sec
...
```
- 串口波特率: 115200
- 心跳间隔: 每 5 秒一次
- 读取串口使用 `/dev/tty.wchusbserial1130`（注意：不是 `/dev/cu.` 前缀）

---

## 烧录操作指南

### 重要发现：此板子不支持自动进入下载模式
**DTR 信号未连接到 GPIO0/BOOT 引脚**。通过 DTR/RTS 触发复位时，`boot:0x1b (SPI_FAST_FLASH_BOOT)` 表示 GPIO0 始终为 HIGH，芯片直接进入正常启动模式。因此 **必须手动操作按钮** 进入下载模式。

### 手动进入下载模式步骤
1. 按住 **BOOT** 按钮 (GPIO 0) 不放
2. 按一下 **RST** 按钮（按下后松开）
3. 等待约 1 秒后松开 **BOOT** 按钮
4. 此时芯片进入下载模式，可以烧录

### 推荐烧录方法：重试脚本 + 手动按钮

**方法 A：使用重试脚本（推荐）**

先启动脚本，脚本会持续重试连接，然后在脚本运行期间按 BOOT + RST 按钮：

```bash
# 脚本路径: /tmp/flash_retry.sh
PY="/Users/maxazure/.espressif/python_env/idf6.1_py3.12_env/bin/python"
PORT="/dev/cu.wchusbserial1130"
BUILD="/Users/maxazure/projects/esp32-bot/build"

for i in $(seq 1 30); do
    echo ">>> Attempt $i/30 <<<"
    $PY -m esptool \
        --chip esp32s3 \
        --port "$PORT" \
        --baud 460800 \
        --before default-reset \
        --after hard-reset \
        write-flash \
        --flash-mode dio \
        --flash-freq 80m \
        --flash-size 16MB \
        0x0 "$BUILD/bootloader/bootloader.bin" \
        0x10000 "$BUILD/esp32-bot.bin" \
        0x8000 "$BUILD/partition_table/partition-table.bin" \
        && { echo "=== FLASH SUCCESS ==="; exit 0; }
    sleep 1
done
```

**方法 B：直接 esptool 命令**

先手动进入下载模式，然后立即执行：

```bash
PY=/Users/maxazure/.espressif/python_env/idf6.1_py3.12_env/bin/python
$PY -m esptool --chip esp32s3 \
    --port /dev/cu.wchusbserial1130 \
    --baud 460800 \
    --before default-reset \
    --after hard-reset \
    write-flash \
    --flash-mode dio --flash-freq 80m --flash-size 16MB \
    0x0 build/bootloader/bootloader.bin \
    0x10000 build/esp32-bot.bin \
    0x8000 build/partition_table/partition-table.bin
```

### 串口监控读取

```bash
# 用 tty 端口（不是 cu 端口）读取串口日志
PY=/Users/maxazure/.espressif/python_env/idf6.1_py3.12_env/bin/python
$PY -c "
import serial, time, sys
s = serial.Serial('/dev/tty.wchusbserial1130', 115200, timeout=0.5)
while True:
    data = s.read(1024)
    if data:
        sys.stdout.write(data.decode('utf-8', errors='replace'))
        sys.stdout.flush()
"
```

### 复位设备（通过串口 DTR/RTS）

```bash
PY=/Users/maxazure/.espressif/python_env/idf6.1_py3.12_env/bin/python
$PY -c "
import serial, time
s = serial.Serial('/dev/tty.wchusbserial1130', 115200)
s.dtr = True; s.rts = True; time.sleep(0.2)
s.rts = False; s.dtr = True; time.sleep(0.1)
s.dtr = False; s.close()
print('Device reset done')
"
```

> DTR/RTS 可以触发芯片复位（EN 引脚已连接 RTS），但无法自动进入下载模式（GPIO0/BOOT 未连接 DTR）。

---

## 注意事项

1. **串口驱动**：CH340K 驱动 (`wch-ch34x-usb-serial-driver`) 已安装，**需在 macOS 系统设置 → 通用 → 登录项与扩展 → 驱动程序扩展** 中批准 `cn.wch.CH34xVCPDriver`，然后重启电脑。
2. **串口端口区别**：
   - `/dev/cu.wchusbserial1130` — 用于 **烧录** (esptool write-flash)
   - `/dev/tty.wchusbserial1130` — 用于 **串口监控** (serial.Serial 读取日志)
3. **Python 版本**：系统默认 Python 3.14 与 ESP-IDF venv 不兼容（venv 基于 3.12），须直接使用 `/Users/maxazure/.espressif/python_env/idf6.1_py3.12_env/bin/python`。
4. **不能自动进入下载模式**：此板子 DTR 未连接 GPIO0，必须手动按 BOOT + RST 按钮进入下载模式。
5. **构建使用 VS Code ESP-IDF 扩展**：通过 ESP-IDF 扩展的 Set Target (esp32s3) → Build 即可，扩展使用自己的 Python 3.14 和 ESP-IDF v5.5.3 环境。
6. **构建输出文件**：
   - `build/bootloader/bootloader.bin` — 引导加载程序
   - `build/esp32-bot.bin` — 应用程序固件
   - `build/partition_table/partition-table.bin` — 分区表
   - `build/flash_args` — esptool 烧录参数文件
