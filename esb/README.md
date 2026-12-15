# Velvet + Pad 三外设 ESB 实验版

基于 codex/pad52840-dual-mode 的 d1e5ad6。仅用于可控环境中的链路测试。协议使用固定地址，没有加密、身份认证或防重放保护。附近同配置设备可能串键，第三方可能读取或伪造按键。不要在此版本中输入密码、触发敏感宏或操作重要系统。

| 设备 | Dongle 模式 | 独立模式 |
| --- | --- | --- |
| Velvet 左手 | ESB pipe 0 → Nano | 识别右手信标后，通过 BLE 身份 1 连接右手 |
| Velvet 右手 | ESB pipe 1 → Nano | 作为 Velvet Pro 主机，通过 USB 或 BLE 连接电脑 |
| Pad16 | ESB pipe 2 → Nano，键位 61–76 | 直接通过 USB 或 BLE 连接电脑 |
| Nano K nRF52833 | ESB 接收，USB / BLE 主机输出，保留 DYA 和扫描仪广播配置 | 不参与独立模式 |

沿用原有物理快捷键。右手先按最上排第一个键，再按最上排最后一个键，保持至少 2 秒后松开。Pad 先按左下角，再按第三行第三键，保持至少 2 秒后松开。Pad 的选择与 Velvet 独立。左手保留自动跟随逻辑，实际唤醒和切换时延待测。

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

[badjeff ESB 模块](https://github.com/badjeff/zmk-feature-split-esb/tree/63800890d4e739fc6462fdc18ae1352ff0db20d6) 提供 NCS ESB 驱动和 MPSL 时隙。prepare.py 只在 Actions 的四个无线目标工作区装入本分支的传输层。Nano 和左手启用 Nordic SDC 共存，独立主机镜像不注入 ESB 依赖。无线速率 2 Mbps，固定信道，未启用单机跳频。

每次按键发送完整位置位图，空闲心跳周期按设备分别为 100、107、114 ms。Nano 收到重复或乱序序号时丢弃该包。每 100 ms 检查一次，连续 700 ms 没有新状态时释放该设备的按键。断连保护不能保证系统开始自动重复前就松键，断网期间完整丢失的短按也无法恢复。

ACK 载荷回传 vldash 和 vlcat，外设上报 vlthalf、vldack 和电量。仅支持这些指定事件，未实现通用 DYA 分体 RPC、远程行为调用和任意大包转发。Pad 灯效沿用本地快捷键。Nano 的 velvet_display 请求 08 01 保留前 48 字节。字节 51 为 0xE1 时，字节 48 的 bit 0、1、2 表示左、右、Pad 在线，偏移 52、56、60 为各自接收的有效状态包计数（小端 uint32）。不要用旧 SMP 字段解释这些字节。

主机测试覆盖帧范围、序号回绕、模拟按键收发、离线释放和模式分流。Actions 需核对实际链接占用、SDC 配置和双镜像边界。实机另需检查三端同时输入、按住时断电、休眠首键、右手切换后左手唤醒、屏幕主题、WPM、电量、扫描仪与 Cube，以及续航。
