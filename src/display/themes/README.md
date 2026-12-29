# 整套屏幕主题

- [cat](cat/README.md)：左右手均为原小猫咪，默认。
- [codex-system](codex-system/README.md)：左 Codex、右系统信息及 CPU 温度，作为一套选择。
- [collection](collection/render.h) 包含双猫打字（2）、星际漫游（3）、黑胶磁带（4）、掌机冒险（5）、工业仪表（6）。

DYA 的 `velvet_display/theme_set` 选择左右配套的主题。原猫咪和 Codex＋系统保留编号 0 和 1。详见[显示模块](../README.md)。

图案修改后，用安装了 Pillow 的 Python 运行 `python3 src/display/themes/collection/generate.py` 重新生成 `art.h`。固件构建直接使用签入的压缩图案。分别带和不带 `-DCONFIG_SHIELD_VELVET_LEFT=1` 编译运行 `src/display/tests/test_collection.c` 即可验证左右屏。传入任意参数可向标准输出导出每套的 8 帧以及满电、未知电量、断连三帧，每帧 1360 字节，最高位在左。
