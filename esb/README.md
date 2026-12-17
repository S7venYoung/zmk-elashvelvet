# Velvet + Pad 三外设 ESB 实验版

基于 codex/pad52840-dual-mode 的 d1e5ad6。仅用于可控环境中的链路测试。协议使用固定地址，没有加密、身份认证或防重放保护。附近同配置设备可能串键，第三方可能读取或伪造按键。不要在此版本中输入密码、触发敏感宏或操作重要系统。

| 设备 | Dongle 模式 | 独立模式 |
| --- | --- | --- |
| Velvet 左手 | ESB pipe 0 → Nano | 识别右手 BLE 信标后，通过独立 ESB 地址的 pipe 0 连接右手 |
| Velvet 右手 | ESB pipe 1 → Nano | 通过 ESB 接收左手，作为 Velvet Pro 通过 USB 或 BLE 连接电脑 |
| Pad16 | ESB pipe 2 → Nano，键位 61–76 | 直接通过 USB 或 BLE 连接电脑 |
| Nano K nRF52833 | ESB 接收，USB / BLE 主机输出，保留 DYA 和扫描仪广播配置 | 不参与独立模式 |

沿用原有物理快捷键。右手先按最上排第一个键，再按最上排最后一个键，保持至少 2 秒后松开。Pad 先按左下角，再按第三行第三键，保持至少 2 秒后松开。Pad 的选择与 Velvet 独立。左手保留自动跟随逻辑，实际唤醒和切换时延待测。

## 左手跟随

右手独立模式持续发送专用 BLE 信标，按键和屏幕数据走 ESB。左手保存目标后重启，切换期间请松开按键。右手使用独立基地址 CA 75 2E 91，只启用左手 pipe 0。空余两个信标条目填零，保持与 Nano 相同的帧长度。左手重启后先使用保存的目标，睡眠中切换模式可能需要等信标重新识别。连续 6 秒收不到信标且失去右手 ESB 确认后回到 Nano。右手关机也可能触发回退。请避免在附近同时运行多套相同固件。

已有配套 ESB Nano 和 Pad 的用户可仅更新左右手。旧版 BLE 分体用户仅测试独立模式也只需更新左右手，切回 Dongle 模式需要匹配的 ESB Nano。

## 构建与迁移

在本分支手动运行 build.yml，选择 all。四件设备需要配套的 ESB 固件，原 BLE 分体固件不能直接连接 ESB Nano。先备份 DYA 设置并保留原版四个固件。更新不要求清空配对，勿默认刷 reset。本包不更新 BL。

| 文件 | 目标 |
| --- | --- |
| velvet_nano_dongle.uf2 | Nano K 接收器 |
| velvet_left_dongle.uf2 | 左手 |
| velvet_right_dongle.uf2 | 右手双镜像包 |
| pad52840_dual.uf2 | Pad 双镜像包 |

禁止将 internal 单槽文件直接刷入设备。回退到 BLE 分体时四端一起回退。

## 传输和验证

直接引用 [damex/zmk-feature-split-esb 的 ca139eb](https://github.com/damex/zmk-feature-split-esb/tree/ca139eb679ffb091d04943a5bcb383c44c5af556)。三条 pipe 共用其传输、跳频、重传、保活和按键恢复代码。接收器根据链路质量决定换频，外设失联后搜索重合信道。采用上游默认 2474–2483 MHz 信道池，保留 2474、2478、2483 MHz 三个锚点，至少保留六个活跃频道。活跃窗口 32 ms，空闲保活 128 ms，失联阈值 700 ms。该阈值不保证在操作系统启动自动重复前释放按键。

### 与上游的差异

- 原版 8 字节按键位图扩至 10 字节，覆盖 0–76，全套必须使用相同协议。Nano 的 ZMK 来源数组扩为 3，Pad 只占用 61–76。
- Cormoran 的短事件用 12 字节名称上限和 24 字节数据上限，适配 48 字节载荷。保留 vldash、vlcat、vlthalf 和 vldack。ESB 模式关掉大包 DYA 分体 RPC 和跨设备矩阵诊断，主机本地 DYA 改键仍保留。Nano 保留本机 Watchdog、Studio 查询和卡死检测，关闭超出载荷限制的 Watchdog 分体 RPC。Pad 无屏，不下发屏幕事件。
- 右手 Dongle 和 Pad Dongle 使用上游 NCS 依赖。Nano、左手和独立右手需要 BLE，另用兼容 Zephyr 4.1 的 SDC SDK 及 [MPSL 时隙辅助代码](https://github.com/badjeff/zmk-feature-split-esb/tree/63800890d4e739fc6462fdc18ae1352ff0db20d6/src/split/esb)，仅引入校验过的 timeslot.c 和 timeslot.h。未采用该项目的 ESB 传输或跳频实现。Nano 和独立右手跳过直接独占 RADIO 的开机能量扫描，保留历史掩码恢复和运行时信道评估。
- Nano 的 velvet_display 请求 08 01 保留前 48 字节。字节 51 是 0xE2 时，字节 48 的 bit 0、1、2 表示左、右、Pad 在线，49 为信道编号，50 为 epoch，52–54 为各自的有符号 RSSI。不要用旧 SMP 字段解释这些字节。

主机测试直接引用适配后的上游 esb_wire.c、esb_keepalive.c、hop_policy.c。Actions 需核对实际链接占用、SDC 配置和双镜像边界。实机另需检查三端同时输入、按住时断电、休眠首键、右手切换后左手唤醒、屏幕主题、WPM、电量、扫描仪与 Cube，以及续航。

### 左手启动诊断

左手在加载设置后先被动扫描，检测到右手信标即选择右手，否则约 1.2 秒后启用保存的地址。ESB 首次申请时隙前完成选址。运行中切换仍需成功保存目标后重启。扫描启动失败时继续尝试扫描，保留上一次目标。

诊断版在左手屏幕应答中交替发送真实绘制次数与诊断字。读取当前接收端 velvet_display 的 08 01 响应，先确认偏移 36 的左手应答年龄在 3 秒内。偏移 23 为 0xE1 时，偏移 20 是最近错误码的有符号低字节，21 是收到的广播数（上限 255），22 的低四位是匹配信标次数（上限 15），位 4–7 依次表示扫描已启动、已加载目标、已请求 ESB 启动、目标为右手。诊断字不代表真实绘制次数。
