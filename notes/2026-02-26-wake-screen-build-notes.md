# 2026-02-26 唤醒屏幕功能构建记录

## 遇到的问题
1. 新增 `espressif/esp-sr` 后，构建报错：`Failed to resolve component 'json' required by component 'espressif__esp-sr'`。
2. 工具链版本不匹配：IDF 6.1 期望 `xtensa-esp-elf esp-15.2.0_20251204`，最初使用了 14.2.0。
3. 代码编译错误：`i2s_port_t` 在当前 IDF 头文件中不可用。

## 解决办法
1. 为 `esp-sr` 增加 `espressif/cjson` 依赖，并新增本地兼容组件 `components/json`（桥接到 `cjson`）满足 `REQUIRES json`。
2. 切换 PATH 到 15.2.0 工具链后重新构建。
3. 将 I2S 通道配置 `.id = (i2s_port_t)1` 改为 `.id = 1`。

## 结果
- `idf.py build`（构建目录：`build_make`）成功。
- 产物包括：
  - `build_make/esp32-bot.bin`
  - `build_make/srmodels/srmodels.bin`
  - `build_make/bootloader/bootloader.bin`
  - `build_make/partition_table/partition-table.bin`

## 经验
- 在 IDF 6.1 + `esp-sr@2.3.x` 组合下，需要确保 `json` 组件兼容（可用本地 alias 组件兜底）。
- 工具链版本必须与 IDF 期望版本一致，否则会在 CMake 阶段直接失败。
- 先把依赖和工具链问题清掉，再看业务代码编译错误，定位会更快。
