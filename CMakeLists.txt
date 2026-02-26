cmake_minimum_required(VERSION 3.16)

# 设置 ESP-IDF 组件管理器
set(EXTRA_COMPONENT_DIRS "")

include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(esp32-bot)
