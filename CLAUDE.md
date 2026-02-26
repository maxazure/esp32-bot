# 项目介绍：

## 项目目标
当前的这个项目是要做一个 ESP32 的项目，它的主要功能是一个对话机器人。

## 第一步 ✅ 已完成 (2026-02-26)
在屏幕上显示 Hello World — 已成功！
- 蓝色背景 + 黄色 "Hello" + 绿色 "World!" + 设备信息
- 串口心跳日志正常运行（每5秒）
- 详细硬件信息和烧录指南见 ESP_DEVICE.md

## 重要规则：
- 每次完成一个任务后，在对话结束之前，必须将当前遇到的问题、解决办法以及经验，都记录在 notes 目录下，并建立一个md文档。
- 请阅读 notes 目录下的文档用来解决一些已知问题

## 参考项目
/Users/maxazure/projects/esp32-xiaozhi/xiaozhi-esp32

## 设备信息
- 芯片: ESP32-S3-N16R8 (QFN56, rev v0.2), MAC: dc:b4:d9:24:3e:f0
- 显示屏: ST7789 TFT 1.54" 240x240 (SPI3_HOST, 80MHz)
- USB 转串口: CH340K (VID:1A86 PID:7523)
- 串口: `/dev/cu.wchusbserial1130` (烧录) / `/dev/tty.wchusbserial1130` (监控)
- 板型: zhengchen-1.54tft-wifi (征辰科技)

## 相关路径
- ESP-IDF (VS Code 扩展): /Users/maxazure/.espressif/v5.5.3/esp-idf
- ESP-IDF (命令行): /Users/maxazure/projects/esp32-xiaozhi/esp-idf (v6.1-dev)
- Python 环境: /Users/maxazure/.espressif/python_env/idf6.1_py3.12_env

## 权限
你可以使用 sudo 权限


## 重要经验

### 烧录流程
1. **构建**: VS Code ESP-IDF 扩展 → Set Target (esp32s3) → Build
2. **烧录**: 必须手动按 BOOT + RST 按钮进入下载模式（此板子不支持自动进入）
3. **推荐**: 先启动 `/tmp/flash_retry.sh` 重试脚本，然后按 BOOT + RST 按钮
4. **验证**: `/dev/tty.wchusbserial1130` 读串口日志 + 屏幕肉眼确认

### 关键注意事项
- CH340K 驱动需在 macOS 系统设置 → 通用 → 登录项与扩展 → 驱动程序扩展 中批准
- **此板子 DTR 未连接 GPIO0**，无法通过 USB 信号自动进入下载模式，必须手动按按钮
- 烧录用 `/dev/cu.` 端口，串口监控用 `/dev/tty.` 端口
- 系统 Python 3.14 与 IDF venv 不兼容，须用 Python 3.12 venv
- 详细烧录命令和脚本见 ESP_DEVICE.md