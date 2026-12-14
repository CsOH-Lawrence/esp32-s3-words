# 俄罗斯方块：ESP32-S3-Touch-AMOLED-2.16

2026-10-23：用户确认允许更换桌面后，已将游戏桌面安装到 COM4 设备。新桌面包含 Blocks 和 Squareline；原有设置、音乐、视频等应用暂时不可用。

安装只写入实际 factory 应用分区内从 `0x20000` 开始的范围，未重写引导程序、分区表或其他分区。对应擦除范围已在本机备份并校验，恢复说明见 `RESTORE-DESKTOP.md`。备份不是整机镜像。

交付压缩包包含新增组件源码、规则测试、电脑试玩程序和说明，不包含 SDK 或官方完整工程。工作区中的完整工程可直接使用本机编译环境重建。移植到另一台电脑时，需要先取得下文指定基线的官方工程，再复制新增组件。

## 已实现

- 10×20 棋盘，七种方块，七袋随机；左右移动、旋转、快速落下。
- 下一块预览、落点提示、消行计分、随等级加速、暂停、重新开始。
- 适配 480×480 触屏；从 Brookesia 桌面启动 `Blocks`，右上角主页按钮返回桌面。
- 切到后台自动暂停；返回后点击 `PLAY` 继续。关闭应用后由 Brookesia 回收定时器和界面。
- 无网络请求，无 SD 卡依赖；支持三个实体按键，并保留触屏操作。
- Windows ARM64 试玩版与 ESP32 组件共用 `blocks_engine.hpp`，绘图分别采用 GDI 和 LVGL。

## 电脑试玩

在工作区运行 `desktop/build/BlocksPreview.exe`，点击 `PLAY`。如果使用交付压缩包，直接运行压缩包根目录的 `BlocksPreview-ARM64.exe`。

鼠标点击界面按钮；左右按钮可按住。键盘：←/→ 移动，↑ 旋转，↓ 软降，空格快速落下，P/Enter 暂停或继续，R 新游戏，Esc 退出。键盘软降是电脑试玩的额外快捷操作。

`BEST` 只在当前程序会话内保留，重启后清零。截图是电脑试玩渲染，不是实物屏幕照片。

## 板载实体按键（v1.1）

进入 Blocks 并点 `PLAY` 后：

| 实体键 | 游戏操作 | 电路读取 |
| --- | --- | --- |
| BOOT | 左移，按住连续移动 | GPIO0，低电平按下 |
| GPIO18 / KEY3 | 右移，按住连续移动 | GPIO18，低电平按下 |
| PWR | 按下一次旋转一次 | 经 BSS138 转换后的 SYS_OUT / GPIO16，高电平按下 |

按键每 20ms 采样，消抖 30ms；左右按住 300ms 后每 100ms 移动一次。同时按住左右时抵消；PWR 按住不连转。暂停、后台、游戏结束时不接受游戏按键，恢复后需要松开之前按住的键再按。

只将 GPIO0/18/16 配置为输入，不改电源芯片寄存器。PWR 长按仍可能触发硬件关机，应短按旋转；BOOT 在开机/复位时仍有启动模式作用，开机时松开。

接线按官方仓库 `schematic/ESP32-S3-Touch-AMOLED-2.16-Schematic.pdf` 的 KEYS 电路核对。`blocks_buttons.hpp` 的消抖、长按重复、暂停恢复、方向抵消和时钟回绕由原生测试验证；实物按键操作需在板上体验确认。

## 源码位置

`examples/esp-idf/03_esp-brookesia/components/brookesia_app_blocks/`

- `blocks_engine.hpp`：不依赖硬件的游戏规则。
- `blocks_buttons.hpp`：不依赖硬件的按键消抖、重复和生命周期过滤。
- `blocks_app.hpp`、`blocks_app.cpp`：Brookesia App 生命周期与 LVGL 9 触屏界面。
- `CMakeLists.txt`、`idf_component.yml`：组件依赖和桌面自动注册。
- `tests/blocks_engine_test.cpp`：原生规则测试。
- `tests/blocks_buttons_test.cpp`：实体按键过滤规则测试。

官方工程基线：Waveshare `ESP32-S3-Touch-AMOLED-2.16`，提交 `225a62bff11b5d0a0b607873860d39485a9a9685`。

## 编译

`build-desktop.cmd` 使用本机 Visual Studio 编译并运行规则测试，再构建 ARM64 试玩版。

`build-game.ps1` 使用工作区的 ESP-IDF 5.5.5、独立 Python 环境及本机既有交叉编译器，只执行 build。第三方组件下载到工作区缓存。独立环境按照 SDK 的 `requirements.core.txt` 与官方 `espidf.constraints.v5.5.txt` 安装依赖，保留版本约束检查。

示例固件的项目名称为 `phone_s3_blocks_demo`，用于和板上的出厂固件区分。

本机为 Windows ARM64，使用工作区的官方 Ninja 1.13.2 ARM64 版本；不覆盖系统构建工具。

## 安装边界

实机启动日志已确认项目 `phone_s3_blocks_demo` 正常启动，CO5300 屏幕和 CST9217 触摸驱动初始化成功，Blocks 与 Squareline 均安装成功；v1.1 的三个按键输入初始化成功，空闲电平为 GPIO0=1、GPIO18=1、GPIO16=0，观察期间未出现 panic 或循环重启。尚未通过实物屏幕检查画面、实际触摸或实体按键游戏操作；电脑试玩截图不能代替这部分验证。

本工程增加的是官方公开示例桌面的游戏组件。公开示例和设备中的完整出厂固件不同，本次安装已替换原桌面程序。安装记录见 `deliverables/installation-result.json`。

要在现有出厂界面增加图标并保留原有全部应用，需要取得厂家对应版本的完整工程或受支持的扩展接口，然后将此组件接入并重新验证。不能把组件文件当作手机安装包直接复制到设备。

官方说明：https://github.com/waveshareteam/ESP32-S3-Touch-AMOLED-2.16/blob/main/docs/firmware.md

## 许可

本次新增的游戏、测试和预览代码使用 MIT 许可，见 `GAME-LICENSE.txt`。官方工程和第三方依赖保留各自原始许可。
