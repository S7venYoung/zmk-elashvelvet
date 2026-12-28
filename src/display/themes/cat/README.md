# 小猫咪主题

左右手共用 160×68 像素猫咪主题。电量取自本手，层号从 1 开始。中间一行分别显示工作模式和按键输出目标。

- 黑底的 `NANO` 表示接收器模式，`SOLO` 表示独立模式。
- `USB` 表示按键发往 USB 主机。`BLE1` 到 `BLE5` 表示按键发往蓝牙主机，编号等于 DYA 从 0 开始的槽号加 1。如果 USB 和蓝牙同时连接，这里只显示 ZMK 当前选中的输出。
- 无可用输出、链路断开或连续 3 秒没有收到有效状态时显示 `--`。
- 三个点一起变实心表示本手链路已连接，空心表示断开。接收器模式下看本手到 Nano 的连接，独立模式下左手看与右手的连接，右手看与主机的连接。

![主题预览](preview.svg)

- `cat_display.c`：LVGL 界面与状态读取。
- `cat_frame.h`、`cat_art.h`、`cat_l8.h`：像素绘制、静态素材和 L8 展开。
- `cat_layer.h`、`cat_layer_relay.c`：原有层状态协议和接收器转发。
- `CMakeLists.txt`：保留 `VELVET_CAT_DISPLAY` 和 Nano 接收器的编译条件。
- `tests/test_cat_display.c`：宿主渲染边界、状态与图像展开检查。
- `tools/draw_cat.py`：可选 Pillow 工具，重新生成本目录的 `cat_art.h`。

在仓库根目录执行宿主检查：

```sh
cc -std=c11 -Wall -Wextra -Werror -Isrc/display/themes/cat src/display/themes/cat/tests/test_cat_display.c -o /tmp/test-cat
/tmp/test-cat
```

素材生成：`python3 src/display/themes/cat/tools/draw_cat.py`（需要 Pillow）。

混合固件由 `dashboard_screen.c` 统一管理显示。DYA 中 `velvet_display` 的 `theme_set=0` 选择双手猫咪，`theme_set=1` 选择左 Codex、右系统。
