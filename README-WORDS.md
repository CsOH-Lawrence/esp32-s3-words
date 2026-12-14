# 背单词（Words）· ESP32-S3-Touch-AMOLED-2.16

## 中学化学资料扩充（2026-10-29，已烧录）

已更新 SD 内的 SCI2 资料库并烧入正式固件：130 条初高中代表反应、225 种带水中性质的化合物、188 项可追溯来源。化合物每页四项、反应每页三条；全部分页字形、点击边界、异常文件回退和电子云缓存检查通过。SD 四个资源校验通过，用户已确认桌面与化学元素详情正常。

本版固件 4,976,480 字节，应用区剩余 1,314,976 字节。此次更新时复现启动白屏，日志停在重复背光设置附近；已移除 BSP 启动显示任务后主程序再次发送的冗余背光命令。BSP 在启动显示任务前已经设置亮度，后续 Settings 调节继续受 GUI 锁保护。修改后 SD 校验与正式桌面启动正常；不改显示参数或分区布局。验证记录见 `deliverables/science/secondary-validation.json`。

## SD 卡、设置与九宫格（2026-10-29，已烧录）

同日早先的周期表任意方向拖动和电子云密度填充版为 4,939,984 字节，应用区剩余 1,351,472 字节；当时启动与 SD 加载检查通过。交互验证记录在 `deliverables/science/interaction-update.json`；下面的 4,907,504 字节为首次 SD/设置版本的历史记录。

已在实机完成四个 SD 文件的写入和 CRC 校验；识别容量为 29,820 MiB。正式固件为 4,907,504 字节，原 6 MiB 应用区剩余 1,383,952 字节。本次只写应用区，保留全部原有应用、学习记录和本机配置。

启动检查确认九个应用注册成功，两套大字库和 3,851 条单词从 SD 加载，自动联网成功，实体返回键已初始化，运行固件与编译产物的校验一致，检查期间未出现崩溃。用户已确认九宫格正常显示且 Settings 可以打开。新 Wi-Fi 切换、亮度与音量的实体操作仍由用户使用时验证；本机测试已覆盖设置页面交互、连接请求竞争和九宫格点击区域。脱敏验证记录见 `deliverables/sd-settings/validation.json`。

## 物理与化学资料工具（2026-10-25，已烧录）

- **Physics**：36 条初中常用公式，按运动与物质、力与压强、浮力与机械、功与能、热学、电学、光与声分类。横滑选分类、上下滑公式目录；点击查看符号、单位、常量取值、适用条件与例题。详情使用 28 px 中文字体并可滚动。
- **Chemistry**：118 个元素，18 列周期表支持任意方向拖动，包括斜向同时移动与按住途中改变方向；从元素格或空白处都能拖动，位移达到 8px 后抑制误点，边缘不会越界。有左右端及镧锕系跳转。点击元素查看原子序数、周期/族、标准原子量、基态电子排布、分层电子数、轨道示意、代表性化合物和常见反应。返回详情前的周期表位置，不必重新找元素。
- 电子云页面绘制 s、p、d、f 轨道的定性点密度示意，仅开放该原子已占据的亚层；它不是整颗多电子原子的精确电子密度，也不表现径向节点。超重元素的预测/实验限制在详情中说明。少见元素没有初中常见反应时明确提示未收录，不编造示例。
- 基础数据来自 [PubChem](https://pubchem.ncbi.nlm.nih.gov/ptable/)，标准原子量采用 [CIAAW 2024 简表](https://ciaaw.org/abridged-atomic-weights.htm)。无标准原子量元素另列 [IUPAC 2022 表](https://iupac.org/wp-content/uploads/2022/07/IUPAC_Periodic_Table-04May22_CRA.pdf)中的同位素质量数，明确区分质量数与原子量。扩展库整理了 130 条配平反应（初中 42、高中 88），225 种化合物全部标有水中性质。77 个有稳定同位素的元素各至少两种代表化合物；氦、氖、氩明确列常温普通稳定化合物的例外。另补铋并保留钍/铀既有条目，注明它们没有稳定同位素。逐项对应的 188 个资料来源见 [化学资料来源](data/science/chemistry-sources.md)。化学缺字使用 Noto Sans CJK 的小子集，许可在 `data/science/FONT-LICENSE.txt`。

更新仍只写原应用分区（0x20000），不重分区。SD 版保留全部现有应用，新增 Settings；学习进度、Wi-Fi/API 配置仍存板载 NVS，下载词库仍有独立 worddata 分区。下面的 SD 数据目录不存密码或 API Key。

化合物与反应编辑源为 `data/science/compounds_light.json`、`compounds_heavy.json` 和 `reactions_secondary.json`；`tools/science/build_data.py` 生成汇总的 `library.json`、字形清单和 42,861 字节数据库。再运行 `node tools/science/font.js` 更新补充字体，最后运行 `tools/storage/build_resources.py` 重建 SD 资源、校验清单和迁移包。组件在 `components/brookesia_app_science`，从 SD 逐元素读取解压，页面不一次加载整个资料库。化合物每页四项，反应每页三条，均可上下滚动，翻页不重建电子云。菜单索引常驻；28/32 像素字库位图在开机时从 SD 校验后载入 PSRAM，显示期间不反复读卡。

SCI2 格式：24 字节小端文件头（标识、版本、条目数、总长度、压缩字典长度、字典原始长度），随后每条 12 字节索引（偏移、压缩长度、原始长度），然后共享字典和逐条 zlib 数据。记录内 U+001F 分隔字段；化合物与反应字段用 U+001E 分隔简介及各条目。原文最多 128 KiB、压缩记录最多 64 KiB；物理记录只接受三字段、化学只接受五字段，各分页段最多 256 条，避免异常文件造成元数据内存膨胀。当前最大原文为 22,713 字节。缺失、截断、格式/版本或条目上限错误时回退内置资料。应用读取 `/sdcard/STUDY/V1/SCIENCE.SCI`，其中目录名是资源部署目录，不等于 SCI2 格式版本。旧固件会拒绝 SCI2 并使用其内置旧资料；更新时需同步升级固件及 SD 文件。

水中性质是通常约 20–25 摄氏度下的定性标签，不能替代具体温度下的精确溶解度。水解、遇水反应、有限溶解、互溶分别说明；晶型/水合态不同的条目不混用，氪研究化合物没有可靠常温水中数据时明确标为资料不足。反应覆盖中学代表性无机链条、电化学、有机物和糖类，不声称穷举所有教材、离子净式、聚合物通式或全部条件变体。

SD 卡使用板载 SDMMC 单线接口（CLK 2、CMD 1、D0 3），只挂载 FAT 文件系统，自动格式化被编译期禁止。专用目录 `STUDY/V1` 包含 `CN28.BIN`、`CN32.BIN`、`WORDS.GZ`、`SCIENCE.SCI`，合计 2,497,480 字节。迁移固件逐项写临时文件、同步并检查长度和 CRC 后改名；正式固件不包含约 1.28 MB 的迁移包，也不包含两套大字库位图。小型 24px 字体和压缩词库/理化资料保留作故障回退。缺卡时可启动但大字库覆盖和排版会降低；正常使用请保持插卡，插拔或换卡后重启。此版不支持运行中重新挂载。

重新生成资料：运行 `tools/storage/build_resources.py`；仅迁移阶段使用 `build-game.ps1 -ProvisionSd`（该固件复制完成后停在提示页），随后必须用不带此开关的 `build-game.ps1` 构建正式桌面。两次均只写应用区，保持原分区表。

Settings 提供亮度 10–100%、音量 0–100%、Wi-Fi 开关、开机自动连接、扫描选网和掩码密码输入；释放滑块后保存，联网成功后保存新网络。音量和网络与 Words 共用；亮度存在 NVS device/brightness。KEY3 可从密码页返回网络列表，再返回设置首页和桌面。桌面显式启用 480×480 样式，九个应用 3×3 排列，图标由实际旧版 98px 调整为 106px，页码只占 16px。

验证：`tests/science_data_test.py` 检查反应配平、电子数、周期表位置和压缩记录；`desktop/science_preview.cpp` 运行真实 LVGL 页面，检查全部详情字形、分类/元素点击、滚动、轨道切换、返回位置与资源释放。`tools/science/native.cmake` 接入已有本机预览构建。预览图在 `deliverables/science`，是本机渲染，不是实机截图。

电子云清晰度与性能：散点和 16 级柔和密度填充由 `tools/science/build_cloud_points.py` 在电脑预生成，保留轨道节点间的空隙；四种轨道各有 650 个散点。设备打开详情或切换轨道时，将压缩色块展开到原有 200×200 RGB565 位图（80,000 字节，优先分配 PSRAM），再叠加散点。新增静态数据约 31 KB，不增加动态图像缓存，SD 文件无需更新。绘制回调不执行随机采样、指数运算或创建数百个散点绘制任务。切换轨道前清理图像缓存，返回/关闭时释放位图；分配失败时显示文字提示。本机验证覆盖真实指针输入的八方向拖动、边界、方向反转、轻触和误点抑制，以及连续 60 次重绘不重新生成位图、20 次轨道切换、118 个元素的缓冲区释放。物理触屏手感与是否完全消除先前的卡死仍需实际使用复测。

## 实体按键与计算工具（2026-10-25）

Words 沿用 Blocks 的硬件映射：BOOT / GPIO0 为左键，KEY3 / GPIO18 为右键，PWR / GPIO16（高电平有效）为确认键。选择题左右循环选项，蓝框表示当前选择，确认提交；答案页左右滚动、确认继续；拼写题触屏输入后可按确认键提交。首页确认开始学习。离开 Words、打开弹窗或等待判题时忽略按键，并在切换题目时要求松键后再按，避免一次长按连续提交。

全局实体返回：BOOT 与 PWR 之外的 KEY3（GPIO18）在 Physics、Chemistry、Calculator、Equations、Graph 和 Squareline 中短按发送系统 BACK 事件。详情页返回列表，计算器编辑层先关闭，应用首页退出到桌面；最近应用页面可返回，桌面空闲时不操作。Words 和 Blocks 前台期间由应用独占此键，完整保留原有选项切换和游戏右移，不添加返回动作。20ms 采样、30ms 消抖，每次按住只返回一次；切换应用或从禁用状态恢复时，已按住的键必须先松开再按。入口为 `main/side_back_key.cpp`，纯逻辑测试为 `tests/side_back_key_test.cpp`。

桌面新增三个离线应用：

- **Calculator**：四则运算、括号、乘方、平方根、正负号、上次结果 Ans；`%` 表示除以 100，例如 `200*15% = 30`。
- **Equations**：解 `a*x^3+b*x^2+c*x+d=0`，可选一次、二次、三次；点系数编辑，支持实根、复根、重根及降次、无解、无穷多解。输入采用双精度计算，结果显示约 10 位有效数字。
- **Graph**：点顶部表达式编辑函数，支持 x、pi、e、四则、乘方、sin/cos/tan、sqrt、abs，以及“更多”中的 asin/acos/atan/ln/log。支持省略乘号，如 `x^2+3x-7`、`2(x+1)`、`(x+1)(x-1)`，也可显式写 `*`；三角函数采用弧度，`ln` 为自然对数，`log` 为常用对数。
- 新函数自动根据当前横轴范围调整纵轴并留出边距，避免 `x^2+3x-7` 的顶点 `(-1.5,-9.25)` 被默认纵轴裁掉。底部左右平移、加减缩放时跟随适配；“范围”编辑坐标界限，其中“复位”恢复默认横轴并重新适配。手动编辑纵轴后保留自定视野，点底部“适配”恢复自动纵轴。没有有效采样值时显示提示。坐标界限仍限制在 ±1,000,000，自动适配只覆盖当前横轴区间内的有效采样值。

[计算器界面预览](deliverables/calculators/calculator-preview.png)使用真实 LVGL 构建代码与示例数据，不是设备拍照。数学引擎测试位于 `tests/math_engine_test.cpp`，交互与渲染检查位于 `desktop/math_preview.cpp`，已纳入本机测试/预览流程。


## 大字阅读版（2026-10-25）

英文主词使用 44 px，较长单词自适应至 40/36 px；中文题干和释义使用 32 px，例句、音标和选项使用 28 px。四个选项纵向排列并按内容扩展；长题干、答案和词本都可上下滑动，带可见滚动条。答案的例句完整显示，不再受原来的 96 字节缓冲区截断。拼写键盘定位也已修正。

[查看真实 LVGL 离屏预览](deliverables/words-large/words-large-preview.png)（使用示例词和示例状态，不是设备拍照）。`tools/vocab/render_lvgl.py` 从实际界面构建函数生成原生 CMake 预览工程，检查长文本滚动、完整例句、换行位置和所有标签字形；不加载设备配置。`node tools/fonttool/gen_cn_font.js` 可重新生成字库，也可在命令后指定 `24`、`28` 或 `32` 仅生成对应字号。

本次固件编译输出为 `build-game/phone_s3_words_demo.bin`。在已有 Words 分区布局上，仅写入 `0x20000` 的应用分区即可；Wi-Fi/API 配置、学习进度和下载词库所在分区不需要重写。


把高考考纲 3500 词装进 2.16 英寸 480×480 的 AMOLED 小屏：四种题型轮换、间隔重复、联网换词库、可选 DeepSeek 助记和在线发音。

## 界面预览

`deliverables/words-screens.png` 是按 `words_app.cpp` 里实际坐标 1:1 画的设计稿（用同样的 Deng 字体和色值渲染），不是实物照片。单屏图在 `deliverables/words-01..05-*.png`。

![五屏预览](deliverables/words-screens.png)

## 已经内置好的东西

- **词库**：3851 条高考考纲词汇，音标 + 中文释义齐全，其中 3546 条带例句和例句翻译。优先从 SD 读取，固件保留压缩备份；完整大字库需要插卡。
- **四种题型**（按记忆阶段自动切换，不是随机糊弄）：
  | 题型 | 形式 | 出现时机 |
  | --- | --- | --- |
  | 英译中 | 看单词，四选一选中文 | 第 0 级（新词） |
  | 中译英 | 看中文，四选一选英文 | 第 1 级、第 4 级 |
  | 拼写 | 看中文，用屏幕键盘拼单词 | 第 2 级、第 5 级 |
  | 听音选词 | 听发音，四选一选单词 | 第 3 级、第 6 级以上 |
- **间隔重复**：Leitner 7 级（1 / 2 / 4 / 7 / 15 / 30 / 60 天）。答对升级、答错降级并当天重排。
- **多次出现**：新词在第一次学习里会出现两次（不同题型）；答错的词 3~4 题之后换一种题型再问一次，最多补 2 次。
- **进度**：存在 NVS 里，重刷固件不丢；重置按钮在设置页。
- **首页**：今日新词 / 待复习 / 已掌握 / 学习中 / 连续天数 / 当日进度条。
- **词本**：全部 / 待复习 / 已掌握三档筛选，分页浏览，每行带记忆等级。
- **设置**：Wi-Fi 扫描连接、词库下载地址、每日新词 5~60、音量、听音开关、AI 开关、DeepSeek API Key、进度重置。

## 你需要准备什么

| 项目 | 是否需要 | 说明 |
| --- | --- | --- |
| microSD 卡 | **SD 版需要** | 大字库、词库与理化资料位于 `STUDY/V1`；下载词库和进度保留原存储位置 |
| TTS / 语音 Key | **不需要** | 发音走公开词典音频接口，联网即可 |
| DeepSeek API Key | 可选 | 只有点「AI 助记」时才用；不填也能正常背单词 |
| Wi-Fi | 可选 | 只影响下载词库、AI 助记、听音题三件事；默认值已写进固件 |

Wi-Fi 名、密码和 DeepSeek Key 放在 `components/brookesia_app_words/secrets.hpp`（已 gitignore，打包时会剔除），通过 `__has_include` 变成出厂默认值；在设置页改过之后以 NVS 里的为准。

离线时：选择、拼写题型完全可用；听音题自动降级成中译英；AI 按钮提示先联网。

## 后续更新与烧录

当前设备已使用下表的 6 MiB 应用分区。正常更新先保留上一版固件备份，再编译正式桌面并**仅写应用区**；SD 文件已经迁移完成时无需重新运行迁移固件。

```powershell
# 1. 编译（只需一次，改动代码后再跑）
.\build-game.ps1

# 2. 仅更新应用，板子插 USB 后确认串口号
& .\.tools\python55\Scripts\python.exe -c 'import sys; sys.path.insert(0,".tools/esptool56"); import esptool; esptool._main()' `
  --chip esp32s3 --port COM4 --baud 115200 --before usb-reset --after hard-reset `
  write-flash --flash-mode keep --flash-size keep --flash-freq keep `
  0x20000 build-game/phone_s3_words_demo.bin
```

上述命令保留分区表、NVS、引导程序和下载词库。`flash-words.ps1` 是早期从 4 MiB 扩展到 6 MiB 应用区的首次安装脚本，不用于当前设备的日常更新。固件内含本机配置，不应公开分发；备份和原始串口日志保存在已忽略的 `.device-backups/`。

当前分区布局：

| 分区 | 偏移 | 大小 |
| --- | --- | --- |
| nvs | 0x9000 | 64 KB |
| phy_init | 0x19000 | 4 KB |
| factory (app) | 0x20000 | 6 MB |
| worddata | 0x620000 | 1 MB |

首次启动日志应当出现：

```
Project name:     phone_s3_words_demo
Install app: Blocks
Install app: Words
VocabStore: ready: dailyNew=20 vol=70 storage=yes
```

桌面会出现 `Words` 图标（蓝色封面 + 红色书签）。点进去就是首页。

## 首次使用

1. **设置 → 无线网络 → 扫描**：选 AP，输入密码，约 5~15 秒连上（凭据存 NVS，下次自动连）。
2. **设置 → AI 助记 → 填写 API Key**：粘贴 `sk-...`，确定。Key 只存在本机 NVS。
3. **首页 → 开始学习**：默认每天 20 个新词 + 全部到期复习词。

词库下载：**设置 → 当前词库 → 下载**。默认地址是 jsDelivr 上的公开高考 3500 词表：

```
https://cdn.jsdelivr.net/gh/pluto0x0/word3500@master/3500.txt
```

可以改成自己的地址。支持两种格式：

```text
#name=我的词库
abandon|əˈbændən|v. 放弃，遗弃|He abandoned the plan.|他放弃了这个计划。
```

或者经典的三行格式（单词 / `[音标]` / 释义），下载默认地址就是这种。下载成功后自动切换并写入 `worddata` 分区，重启仍在；点「内置」可以随时切回自带词库。

## 实现说明

源码位置：`examples/esp-idf/03_esp-brookesia/components/brookesia_app_words/`

| 文件 | 作用 |
| --- | --- |
| `vocab_engine.hpp` | 纯逻辑：Leitner 调度、队列、四种题型出题、进度序列化。不依赖 LVGL/ESP-IDF，可在 PC 上跑测试 |
| `vocab_data.cpp` | 词库加载：内置 gzip → zlib 解压到 PSRAM；下载文本 → 解析成 `Word[]` |
| `vocab_store.cpp` | NVS 存设置/统计/进度；`worddata` 裸分区存下载词库（带 CRC） |
| `vocab_net.cpp` | Wi-Fi STA、扫描、HTTPS（证书包）、SNTP 对时 |
| `vocab_audio.cpp` | 有道 dictvoice MP3 → minimp3 解码 → 线性重采样 22.05 kHz → ES8311 |
| `words_app.cpp` | LVGL 9 界面、页面路由、后台任务（下载/AI/发音/扫描） |
| `fonts/font_cn_18.c` | Deng 18px 4bpp，2739 个汉字子集，由词库自动统计生成 |
| `data/wordbank.vwb.gz` | 词库二进制（510 KB → gzip 246 KB），`EMBED_FILES` 编进固件 |

数据管道（可复现）：

```powershell
python tools\vocab\build_wordbank.py           # 词表 -> data/wordbank.vwb.gz + 字符集
node  tools\fonttool\gen_cn_font.js            # 字符集 -> fonts/font_cn_18.c
```

原生测试：`tests\vocab_engine_test.cpp`，覆盖新词排课、选项去重、答错降级重排、题型切换、进度往返、离线降级。用 `build-desktop.cmd` 一起跑，或用任意 C++11 编译器：

```powershell
g++ -std=c++11 -O2 -I examples\esp-idf\03_esp-brookesia\components\brookesia_app_words tests\vocab_engine_test.cpp -o tests\build\vocab_engine_test.exe
```

### 这台机器的内部 RAM 才是硬约束

512 KB SRAM 里，Brookesia + LVGL + AMOLED + Wi-Fi 已经占掉大部分，屏幕每帧还要一段**连续**的内部 DMA 内存做 SPI bounce buffer。实测（内部 RAM 剩余）：装完应用 81 KB → 词库载入 78 KB → Wi-Fi 起来 41 KB。所以做了下面这些改动，每处都在代码里留了注释：

| 位置 | 改动 | 原因 |
| --- | --- | --- |
| BSP `esp32_s3_touch_amoled_2_16.c` | `buffer_height` 50 → 4 | 刷新带每帧要在内部 RAM 申请等大的 DMA bounce buffer；50 行 = 48 KB 根本抢不到，4 行只有 3.8 KB，碎片化之后也能拿到 |
| 同文件 `bsp_display_start` | LVGL 任务栈 8 KB → 14 KB | 应用在事件回调里建整页控件，8 KB 会在 printf/深调用处炸栈（表现为 Guru Meditation + 重启） |
| `sdkconfig` | Wi-Fi 静态 RX 4 / 动态 RX·TX 8 | 默认 10/32/32，光缓冲就吃掉 20 多 KB |
| `sdkconfig` | `MBEDTLS_EXTERNAL_MEM_ALLOC` + `MBEDTLS_DYNAMIC_BUFFER` | TLS 缓冲放 PSRAM：内部 RAM 碎片化时 16 KB 连续块申请失败（`MBEDTLS_ERR_SSL_ALLOC_FAILED`），HTTPS 全挂。注意 IN_CONTENT_LEN 必须留 16 KB，压到 4 KB 会因证书链记录过大报 `-0x7100` |
| `sdkconfig` + `vocab_lv_mem.c` | `LV_USE_CUSTOM_MALLOC`，LVGL 堆落到 PSRAM | 见下节。改完后首页建好仍有 38 KB 内部 RAM（之前 17 KB）|
| BSP `esp32_s3_touch_amoled_2_16.c` | 绘制缓冲 `use_psram=false`，10 行 / 9.6 KB | PSRAM 缓冲每次刷新都要拷一份到内部 DMA 缓冲，而拷的时候如果 NVS 正在写 flash，PSRAM 就不可访问，表现为**屏幕花屏/文字乱码 + 随后整机卡死** |
| `vocab_net.cpp` | 开机 3 秒后才启 Wi-Fi，失败自动重连 5 次 | 抢先启 Wi-Fi 会占掉首帧需要的连续 DMA 内存；首次握手偶发 `reason=2`，重连一次就好 |

界面也因此改成**按需建页**：首页常驻，学习/词本/设置第一次进入才创建，离开词本/设置就销毁；拼写键盘只在拼写题时建、答完就删。实测建完首页 17 KB、开着一节学习会话 10.5 KB 可用，画界面和 TLS 都够，但这也是这台机器真正的天花板——以后要加功能，先看内部 RAM。

### LVGL 的堆为什么必须在 PSRAM

LVGL 默认用 C 库的 `malloc`，在这块板上等于向内部 RAM 要内存。一个 480×480 的中文页面大约要 20 KB 对象 + 每个字形一份 A8 绘制缓冲，内部 RAM 只剩十几 KB 时就开始丢字形（**看起来就是中文乱码/缺笔画**），再建一页（学习页）时直接分配失败，`lv_obj_*` 拿到空指针，整机卡死。

所以 `vocab_lv_mem.c` 实现了 LVGL 的自定义分配器（`lv_malloc_core` 等），对象、样式、字形缓冲全部走 PSRAM（8 MB，3.7 MB 空闲），只有 PSRAM 也失败时才退回内部 RAM。代价是 PSRAM 访问慢一点，换来的是内部 RAM 稳定在 38–47 KB。

反过来，**绘制缓冲必须留在内部 RAM**。放在 PSRAM 时，SPI DMA 不能直接读，驱动每次刷新要先拷到内部 bounce buffer；如果拷贝那一刻有别的任务在写 flash（NVS 存进度），PSRAM 会因为 cache 关闭而不可访问，拷贝出错 → 花屏，紧接着总线竞争把整机拖死。这就是「点开始学习就卡死」的直接原因。顺带把 NVS 写做了 2 秒节流（`Store::flushStats`），避免每答一题就阻塞一次 LVGL 任务。

### 字体为什么不做压缩

`lv_font_conv 1.5.3` 输出的 RLE 压缩字体（`bitmap_format = 1`）在这块板子上每个汉字都渲染成一坨横条/方块。LVGL 9 把 `1` 定义为"压缩 + 行间 XOR 预滤波"，而转换器并不做预滤波，改成 `2`（`COMPRESSED_NO_PREFILTER`）也一样错——整条 bit-level RLE 流与 LVGL 9.4 的 `rle_init/rle_next` 对不上。

所以 `gen_cn_font.js` 直接加 `--no-compress`，字体走 PLAIN（`bitmap_format = 0`），LVGL 按连续 4bpp 位流直读 `glyph_bitmap`。代价是 `font_cn_18.c` 从 2.38 MB 源码涨到 2.89 MB、固件大 120 KB（4.29 MB / 6 MB 分区，余 32%），换来的是不用赌转换器和渲染库的版本匹配。

验证方法（`tmp/glyph_plain2.png` 就是这么来的）：把 `glyph_bitmap`、`glyph_dsc`、`unicode_list_N` 解析出来，按"高 nibble 在前、跨行连续、不按行字节对齐"读 4bpp，直接画成 PNG 对字形。注意最后一条——LVGL 在 `stride_in == 0` 时位图是连续位流，按 `ceil(box_w*4/8)` 逐行取整会解出错位图，看着就像字体坏了。

### 为什么用裸分区而不是 FAT

下载词库只在用户点「下载」时写一次，为此挂一个 FAT 分区要在首次启动时格式化 1~10 MB，界面会卡十几秒。改成手写 16 字节头（magic + 长度 + CRC）+ 原文，直接 `esp_partition_write`，几毫秒完成，也不用担心文件系统损坏。AI 助记的缓存只放内存，重开重新生成。

### 发音为什么能不要 Key

`https://dict.youdao.com/dictvoice?audio=word&type=2` 返回 48 kHz MP3。ESP32-S3 没有音频解码器，所以内置了 minimp3（CC0，约 40 KB flash），解码后线性重采样到板子 I2S 固定的 22.05 kHz，再喂给 ES8311。一次请求约 12 KB，1 秒左右出声。

## 上机验收清单

烧录后按这个顺序点一遍，出问题好定位：

1. 桌面上出现 `Words` 图标，点进去 3 秒内出首页（不应白屏/重启）。
2. 首页显示「共 3851 词」，新词 20、待复习 0。
3. 点「开始学习」→ 第一题是英译中，四个选项不重复；答完约 0.75 秒后翻到词卡。
4. 词卡上音标完整（`/əˈbændən/` 不应缺字母），例句和翻译都在。
5. 点「发音」应听到美式读音；听不到先看串口是否有 `VocabNet: http 200` 与 `VocabAudio: played ...`。
6. 设置 → 扫描 → 选 AP → 输密码 → 出现「Wi-Fi 连接成功」。
7. 设置 → 下载 → 出现「已切换：xxxx 词」；重启后仍是下载的词库。
8. 设置 → 填写 API Key → 回到词卡点「AI 助记」→ 出现助记文本。
9. 拼写题：键盘能输入，输错会有红底反馈并重排。
10. 退出应用再进，进度仍在（首页「已掌握/学习中」数字不变）。

## 已知限制

- 发音、AI、下载都要联网；离线时听音题会静默降级成中译英（不弹窗打断）。
- 没连 Wi-Fi 时拿不到真实时间，每次冷启动算作新的一天，间隔会偏快。连过 Wi-Fi 并完成 SNTP 后按真实日期计算。
- 本仓库的验证到「编译通过 + 启动日志」这一层；屏幕排版、触摸、喇叭出声需要你上机确认后再微调。
- 桌面仍是 Brookesia 示例桌面，`Blocks` 游戏保留；原厂的设置/音乐/视频等应用在替换桌面时已经不可用，恢复方法见 `RESTORE-DESKTOP.md`。
- 词库与例句来自公开高考词表（pluto0x0/word3500）与开源词书（KyleBing/english-vocabulary），仅供个人学习使用。
