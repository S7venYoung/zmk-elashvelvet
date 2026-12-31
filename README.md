# Velvet46 + Pad16 · ESB 接收器与 BLE 独立模式

本分支 `codex/hybrid-ble-standalone` 基于 ZMK。Velvet46 左右手各装两套镜像，每只手只需刷一个 UF2。插着 Nano 时，两手分别通过 ESB 连接接收器。独立使用时，左手通过 BLE Split 连接右手，右手通过 USB 或蓝牙连接电脑。Pad16 可以共用 Nano，也可以单独使用。

> **ESB 链路没有加密、认证和防重放保护。** 不要输入密码，也不要使用含密码的宏。附近使用相同地址的键盘会互相串键。

[更新日志](releases/velvet-hybrid-2026-12-29.md) · [特性](#特性) · [检查 Bootloader](#检查-bootloader) · [刷固件](#刷固件) · [自动切换](#自动切换) · [改键](#改键) · [资源占用](#资源占用) · [移植](#其他键盘怎么用) · [构建](#构建) · [文档](#文档)

## 特性

| 特性 | 说明 |
| --- | --- |
| 双模切换 | Dongle 模式：左手、右手、Pad 各自连 Nano 接收器。独立模式：右手直接连电脑并接收左手，Pad 直接连电脑 |
| 自动切换 | 右手根据 Nano 是否在线切换模式，左手跟随。电脑只需配对右手 |
| ESB 防丢键 | 左手每 1 ms 处理一次发送，未确认的按键最长重发 150 ms，接收端按序号补漏和去重 |
| 共用键位 | 键位、宏（前 4 个）、组合键（前 4 个）和 16 个 Tap Dance 在两种模式间同步 |
| DYA Studio | 改键、宏、组合键、Tap Dance、鼠标行为、默认层等 |
| 屏幕和灯效 | 左右手 nice!view 主题；Pad 27 种 RGB 灯效 |
| 卡死恢复 | 修复右手和 Pad 独立模式的 USB 卡死；右手独立模式卡死后约 8 秒自动重启 |

改动原因和实测情况见 [修复历史](docs/fix-history.md)。

### 支持的硬件

| 设备 | 主控 | 应用起始地址 |
| --- | --- | --- |
| Velvet46 左右手 | nice!nano，nRF52840，S140 6.1.1 | `0x26000` |
| Pad16 | Rasi 板，nRF52840，S140 7.3.0 | `0x27000` |
| Nano K 接收器 | nRF52833，无 SoftDevice | `0x1000` |

三种板子的固件和 Bootloader **不能混用**。

## 检查 Bootloader

刷双镜像固件前，先确认 Bootloader（BL）版本。进入 BL 后，打开启动盘里的 `INFO_UF2.TXT`，看版本号、Board-ID 和 SoftDevice。

**左右手都要检查。** 左手应用区最后一个地址为 `0xe6fff`，右手为 `0xe1fff`。旧版 Bootloader 可能只能写入前一部分，导致切到独立模式时无法启动。

| nice!nano BL | UF2 可写到 | 双镜像 |
| --- | --- | --- |
| 0.6.0 | `0xAD000` | **不能用**，后半部分写不进去 |
| 0.6.1 及以上 | `0xEA000` | 空间足够 |
| **0.9.2（推荐）** | `0xEA000` | 镜像选择器按此版本适配 |

高于 0.9.2 的版本尚未在这套固件上测试。已使用兼容 Bootloader 的设备可直接[刷固件](#刷固件)。

### 更新 nice!nano 的 BL

1. 用 DYA 备份键位。**更新会覆盖部分应用区，也可能清掉右手独立模式的设置。**
2. 核对 `INFO_UF2.TXT`：Board-ID 是 nice!nano，SoftDevice 是 S140 6.1.1。不一致就不要刷，兼容板请用卖家提供的 BL。
3. 下载 [`update-nice_nano_bootloader-0.9.2_nosd.uf2`](https://github.com/adafruit/Adafruit_nRF52_Bootloader/releases/download/0.9.2/update-nice_nano_bootloader-0.9.2_nosd.uf2)，拖入启动盘。写完自动重启前不要断电。
4. 重新进入 BL，确认版本变成 0.9.2。
5. 重新刷入键盘固件。

### 其他两块板

- **Nano K 接收器**：普通固件更新不需要更新 BL。需要短插拔恢复，或 macOS 复制中断时，再看 [Nano BL 说明](bootloader/README.md)。它的 BL 更新会清除设置和配对，必须按 01 → 02 两步完成。
- **Pad16**：使用 Rasi BL，不要刷 nice!nano 的 BL。要求和修正版的构建方法见 [Pad 硬件说明](pad/README.md#rasi-bl-short-power-cycle-recovery)。

## 刷固件

**七套主题和双 Shift 快捷键需要配套的左右手与 Nano 固件。** 从本分支前一版升级无需重置、重新配对或重刷 Pad。详见[更新日志](releases/velvet-hybrid-2026-12-29.md)。

登录 GitHub，下载 `3974bec` 的[左右手构建](https://github.com/S7venYoung/zmk-elashvelvet/actions/runs/52439616976)和 [Nano 构建](https://github.com/S7venYoung/zmk-elashvelvet/actions/runs/52439621459)，在各自的 Artifacts 区域选择下表对应的产物并解压。需要 Pad 或产物已过期时，可在本分支[构建](#构建) `target=all`。**不要刷名称带 `DO-NOT-FLASH` 的内部产物。**

| 设备 | 产物 | 文件 |
| --- | --- | --- |
| Nano | `pad-dual-shared-nano` | `velvet_nano_dongle.uf2` |
| 右手 | `velvet-dual-firmware` | `velvet_right_dongle.uf2` |
| 左手 | `velvet-dual-firmware` | `velvet_left_dongle.uf2` |
| Pad | `pad52840-dual-firmware` | `pad52840_dual.uf2` |

1. 用 DYA 备份 Nano、右手独立模式和 Pad 独立模式的配置。
2. 首次安装整套固件时，依次刷 Nano、左手、右手。使用 Pad 时再刷 Pad。每台设备只刷上表中对应的文件，普通更新无需 reset。
3. 首次使用时，先在 Dongle 模式停手约 20 秒，再切到独立模式。首次同步以 Nano 为准。

从旧单镜像或纯 ESB 方案迁移时，请成套更新 Velvet 左右手和 Nano。跨键位同步格式升级时，Nano、右手和参与同步的 Pad 也要一起更新，详见[键位同步规则](src/keymap_sync/README.md)。

## 使用

### 自动切换

| 操作 | 键盘响应 |
| --- | --- |
| 拔下 Nano | 失联至少 3 秒后轻按右手普通键。若开机后从未连上 Nano，先等 5 秒。右手再等约 800 ms 确认失联，随后重启进入独立模式，左手自动跟随。触发切换的按键可能丢失。 |
| 插回 Nano | 接到电脑的数据口，保存 DYA 改动并松开两手按键。停打至少 3 秒后，右手会周期性扫描 Nano 的蓝牙广播。检测到标记后，右手通知已连接的左手一起重启，两手分别连回 Nano。右手可保持 USB 连接。 |

首次用蓝牙连接电脑时，在独立模式下配对右手 `Velvet Pro` 即可。左手会自动连接右手。

**插回后没有自动切换？** 如果上次用快捷键进入独立模式，需要再用快捷键切回 Dongle 才会恢复自动切换。若是拔掉 Nano 后自动进入的独立模式，请确认 Nano 的 USB 键盘已就绪、DYA 已保存，并停止打字。详见[回切时序与诊断](velvet/dual/README.md#自动切换)。

### 手动切换

先按住第一个键，再按住第二个键，至少 2 秒后都松开。设备会重启并记住模式。

| 设备 | 第一个键 | 第二个键 |
| --- | --- | --- |
| Velvet 右手 | 最上排第一个键 | 最上排最后一个键 |
| Pad16 | 左下角 | 第 3 排第 3 个键 |

切换时请松开双手按键，等左手跟随。Pad 只支持手动切换，不跟随 Velvet。

### 改键

用 Chromium 内核浏览器打开 [DYA Studio](https://studio.dya.cormoran.works/)。Dongle 模式连接 Nano，独立模式连接右手或 Pad。

- 改动要先**保存**，再切换模式才会同步，不会实时传递。
- 在 Nano 保存后，停手约 10 秒再切换；从独立模式切回后，停手约 20 秒。
- 两边改了同一个键，以 Nano 为准。

完整规则见 [键位同步说明](src/keymap_sync/README.md)。

### 左右屏主题

**同时按一下左右 Shift**（左右手各自第 4 排最外侧的键），两块屏一起切到下一套。默认按编号 0 到 6 循环。两手都报告已安装网页主题后，6 后面会多出 7，再回到 0。松开时生效。长按 2 秒再松开，开启 Velvet Link，保持当前主题。无需打开 DYA 或重启。

切换主题编号时，左右屏各自从中缝向外展开新画面，约 0.4 秒。连续切换会从当前画面直接过渡到新选择。独立模式和 Dongle 模式都支持，开机首帧和日常状态刷新跳过转场。

为避免打字时误触，先停打约 0.2 秒，再在 80 毫秒内按下两个键。组合键按物理位置识别，DYA 改键后仍用这两个位置。单独按 Shift 仍用原键位，等待组合时最多延迟 80 毫秒，按下其他普通键会提前结束等待。

Dongle 模式由 Nano 自动保存，独立模式由右手自动保存。两种模式分别记忆。也可在对应设备的 DYA Studio → Custom Settings 中设置 `velvet_display/theme_set`，输入编号后点 Persist。

| 编号 | 主题 | 左屏 / 右屏 |
| ---: | --- | --- |
| 0 | 原版猫咪（默认） | 猫咪 / 猫咪 |
| 1 | Codex＋系统 | 用量与重置时间 / CPU、内存与温度 |
| 2 | 双猫打字 | 白猫 / 黑猫 |
| 3 | 星际漫游 | 宇航员 / 环形行星 |
| 4 | 黑胶磁带 | 黑胶唱片 / 磁带 |
| 5 | 掌机冒险 | 像素机器人 / 终点旗帜 |
| 6 | 工业仪表 | 左手电量 / 右手电量 |
| 7 | [Velvet Studio](https://dya.19009188.xyz/velvet/) 自定义 | 左右独立图案、动画和状态布局 |

#### 蓝牙连接 Velvet Link

电脑继续使用原来的 USB 或 BLE 输出。双手连接正常时，同时按住左右 Shift 至少 2 秒再松开。60 秒内在 [Velvet Studio](https://dya.19009188.xyz/velvet/) 选择「写入键盘」和「蓝牙」，连接 **Velvet Link**。可直接选择已有主题，或上传自定义项目。使用支持 Web Bluetooth 的 Chrome，iPhone Safari 暂不支持直连。不要在手机系统设置里点 Velvet46 或 Velvet Pro，那两个名称用于打字。

Dongle 模式由 Nano 开启，独立模式由右手开启。两台主控各有一个单独的 Velvet Link 绑定，不占用 5 个键盘配对槽。首次在可信环境中按住双 Shift 4 秒松开，60 秒内用手机 App 连接并配对。此后主控低频广播，打开 App 会搜索已记住的设备并自动加密同步，完成后断开。未绑定时，按住 2 秒至不足 4 秒只临时开放主题，不授权保存手机绑定。首次使用另一种模式时需在该主控上单独配对。手机 App 会记住选择的设备，网页仍按浏览器授权规则选择。

换手机时先退出 App 并断开 Link。在当前模式同时长按双 Shift 10 秒再松开，30 秒内再长按 10 秒并松开，清除该主控的 Link 绑定。然后在手机蓝牙设置中忽略旧的 Velvet Link，重新开启窗口配对。只执行一次长按不会清除绑定。无需清空键盘主机槽。

此功能需要更新 Nano 和右手的配套版本。已刷上一个支持双 Shift 转场和 USB 传图的版本时，可保留左手。先备份自定义项目，重刷手部会覆盖该手图案。尚需实机验证并行连接、延迟和耗电。

#### 从网页写入一套主题（USB）

1. 首次使用请更新本版左右手和 Nano，无需 reset 或重刷 Pad。以后换图案、动画和布局只需重新写入主题。
2. Dongle 模式下，保持 Nano 插着电脑，两手连接 Nano。独立模式下，用 USB 数据线连接右手并选择 USB 输出。关闭占用串口的 DYA 或串口工具。
3. 在桌面版 Chrome 或 Edge 打开 [Velvet Studio](https://dya.19009188.xyz/velvet/)，预览后导出 JSON 备份，点「写入键盘」，选 Nano 的 Velvet46 串口，或独立模式右手的 Velvet Pro 串口。保持两手唤醒，等页面确认两手校验成功，当前模式自动选中 7。
4. 每只手保留一个自定义图案（最多四帧，每秒一帧）。重新写入会替换这一套。传输中断后请重传整套，尤其是仅一手提交成功时。日常断电和切模式保留图案，重刷双镜像 UF2 会覆盖主题区，届时可从 JSON 恢复。

Dongle 上传每包最多携带 12 字节图案数据，每次只等待一包应答，两手依次处理。按键按住期间和最后一次按键变化后 500 ms 暂停传图，保存前等待松键且空闲 2 秒。保存在线程最低优先级运行，ESB 手部使用 2 ms 分段擦除，并在段间让出 CPU；按键出现则中止保存并重试。写入 Flash 仍可能产生短时延迟，连续打字和连接性能需刷机后实测。网页可取消上传，取消后未提交的数据会保留旧主题，若只提交了一手则需重传整套。

主题区占两手各自 Dongle 镜像末尾的 8 KiB（左手 0x89000–0x8AFFF，右手 0x61000–0x62FFF）。独立模式镜像起点、配对、模式记录和键位同步区地址保持不变。

新增的五套都显示本手电量、层号、运行模式（NANO 或 SOLO）和当前输出（USB、BLE1–BLE5 或 `--`）。双猫和唱片磁带每秒更新一帧。跳动条是装饰动画，输出断开时停止。升级请同时更新左右手与 Nano，无需刷 reset。

## 资源占用

Velvet46 每只手的 nRF52840 有 1 MiB Flash 和 256 KiB RAM。下表为新增五套主题前的历史数据，来自 [`96befeb` 的构建产物](https://github.com/S7venYoung/zmk-elashvelvet/actions/runs/52241558265)。`7a53082` 仅调整 Nano 广播，左右手仍用这组镜像。

| 设备与模式 | Flash 已用 / 分区 | 分区占用 | UF2 对齐后剩余 | 静态 RAM 已用 / 占比 |
| --- | ---: | ---: | ---: | ---: |
| 左手 Dongle | 383.93 / 400 KiB | 95.98% | 16 KiB | 107.54 KiB / 42.01% |
| 左手独立 | 366.59 / 368 KiB | **99.62%** | **1.25 KiB** | 132.70 KiB / 51.84% |
| 右手 Dongle | 163.82 / 240 KiB | 68.26% | 76 KiB | 68.88 KiB / 26.90% |
| 右手独立 | 452.90 / 508 KiB | 89.15% | 55 KiB | 190.20 KiB / 74.30% |

两份镜像各占固定的 [Flash 分区](velvet/dual/README.md#镜像布局)。表中旧版左手独立镜像按 256 字节对齐后只剩 **1,280 字节**，无法直接借用 Dongle 分区的空闲空间。七套主题版将左手未使用的 26 号默认字体改为与右手相同的 12 号，分区不变。两种模式每次只运行一个，RAM 占用无需相加。静态 RAM 来自链接结果，运行时峰值尚未测量。

## 其他键盘怎么用

**先更新 BL，再移植固件。** 双镜像需要 nRF52840 和足够大的 UF2 写入范围，nice!nano 请先按[上面的步骤](#更新-nicenano-的-bl)更新到 0.9.2。

这个分支**不是可以直接加进 `west.yml` 的通用模块**：构建时会给 ZMK 和 ESB 驱动打补丁，键数、地址和分区也按 Velvet 与 Pad 写死。请按需要选择：

| 需求 | 做法 |
| --- | --- |
| 只要 ESB 分体 | 引用上游模块（方法一） |
| 要双模、防丢键或共用键位 | fork 本分支后移植（方法二） |

两种方法都没有在其他键盘上实测。

### 方法一：只引用上游 ESB 模块

在自己的 `config/west.yml` 中加入本分支使用的版本：

```yaml
manifest:
  projects:
    - name: zmk-feature-split-esb
      url: https://github.com/damex/zmk-feature-split-esb
      revision: ca139eb679ffb091d04943a5bcb383c44c5af556
      import: true
```

左右手和接收器的 `.conf` 都加上：

```ini
CONFIG_ZMK_SPLIT=y
CONFIG_ZMK_SPLIT_BLE=n
CONFIG_ZMK_SPLIT_WIRED=n
CONFIG_ZMK_SPLIT_ESB=y
CONFIG_ESB_MAX_PAYLOAD_LENGTH=48
```

接收器另加 `CONFIG_ZMK_SPLIT_ROLE_CENTRAL=y`。设备树写法见[上游说明](https://github.com/damex/zmk-feature-split-esb/tree/ca139eb679ffb091d04943a5bcb383c44c5af556)，也可以参考本仓库的 [`esb/radio.overlay`](esb/radio.overlay)。这种方式不含本分支的双模、左手重发修复和键位同步。

### 方法二：fork 本分支

```bash
git clone -b codex/hybrid-ble-standalone https://github.com/S7venYoung/zmk-elashvelvet.git
```

在 GitHub 上 fork 时取消勾选“仅复制默认分支”，再把 `codex/hybrid-ble-standalone` 设为 fork 的默认分支。移植时至少要修改以下内容。

| 内容 | 文件 |
| --- | --- |
| 键盘定义和默认键位 | `boards/shields/`、`config/` |
| ESB 地址，**必须换成自己的** | `esb/radio.overlay` 的 `base-address`、`esb/adapter.py` 的 `HOST_ADDRESS` |
| 左手跟随用的蓝牙信标 UUID，**必须更换** | `velvet/dual/link.h` |
| 键数和设备编号（现为 61 + 16 = 77 键） | `esb/adapter.py`、`src/keymap_sync/ks_core.h` |
| 切换模式的按键位置 | `velvet/dual/policy.h` |
| Flash 分区和同步区地址 | `velvet/dual/left_layout.h`、`velvet/dual/layout.h`、`CMakeLists.txt` |
| 构建目标和检查项 | `velvet/dual/prepare_build.py`、`velvet/dual/collect.py`、`build.yaml` |

SoftDevice 或 BL 与 nice!nano 不同时，还要修改 `velvet/dual/selector.c` 和 `selector.ld`，否则可能无法启动。没有屏幕的键盘要去掉 `nice_view_custom` 和主题配置。

移植后先跑通测试，再准备好 SWD 恢复手段刷第一台设备。

## 构建

固件只用 GitHub Actions 手动构建，推送不会触发：**Actions → Build ESB dual images and shared Nano → Run workflow**，选择本分支和目标。

| `target` | 构建内容 |
| --- | --- |
| `all` | 全部设备 |
| `velvet` | 左手和右手 |
| `pad` | Pad 和 Nano |
| `nano` | 仅 Nano |

键位同步的逻辑测试可以在电脑上运行：

```bash
sh src/keymap_sync/tests/run.sh
```

## 文档

- [修复历史和未验证项](docs/fix-history.md)
- [键位同步规则](src/keymap_sync/README.md)
- [ESB 协议、限制和诊断](esb/README.md)
- [Velvet 双镜像和分区](velvet/dual/README.md)
- [Pad16 使用、灯效和分区](pad/dual/README.md)
- [Nano Bootloader](bootloader/README.md)
- [历史 BLE 版资料](docs/legacy-ble.md)

## 致谢

- [damex/zmk-feature-split-esb](https://github.com/damex/zmk-feature-split-esb)：ESB 分体传输
- [badjeff/zmk-feature-split-esb](https://github.com/badjeff/zmk-feature-split-esb)：MPSL 时隙辅助代码
- [cormoran](https://github.com/cormoran)：ZMK DYA 分支和 DYA 模块
- [DoctorWangWang/dactyl-pro-ball-v2](https://github.com/DoctorWangWang/dactyl-pro-ball-v2)：键位同步流程参考
- [Adafruit nRF52 Bootloader](https://github.com/adafruit/Adafruit_nRF52_Bootloader)
