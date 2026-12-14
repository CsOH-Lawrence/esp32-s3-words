# 恢复原桌面

2026-10-23 安装游戏桌面及 v1.1 实体按键更新时，仅写入 COM4 设备的 factory 应用分区，从 `0x20000` 开始。当前程序长 2,629,936 字节，累计擦除窗口为 `0x20000` 至 `0x2A2FFF`，共 2,633,728 字节。

初次安装前已完整读取并校验原窗口；v1.1 多覆盖的一个 4KB 扇区也在覆盖前读取。合并后的原厂数据保存在本机：

`.device-backups/2026-10-23/original-factory-with-buttons-write-window.bin`

SHA256：`37debc21b130b853a8d6d6cc62cfe01cb64ac77577a3971214a88be25c75010f`

这是原固件被覆盖范围的原始扇区备份，不是完整固件或整机镜像。该范围以外的数据保留在设备中。恢复本次程序替换时，将这份数据原样写回 `0x20000` 即可；不要将其作为完整应用镜像重新打包。

以下命令仅供将来决定恢复时使用，本次安装后未执行。先在项目根目录校验文件大小和 SHA256，再连接同一台设备并执行：

```powershell
& '.\.tools\python55\Scripts\python.exe' -u -c 'import sys; sys.path.insert(0,".tools/esptool56"); import esptool; esptool._main()' --chip esp32s3 --port COM4 --baud 115200 --before usb-reset --after hard-reset write-flash --no-progress --flash-mode keep --flash-size keep --flash-freq keep 0x20000 .device-backups\2026-10-23\original-factory-with-buttons-write-window.bin
```

恢复时同样只写此窗口，不擦除整片闪存，不重写分区表、引导程序或文件系统。需要看到写入校验成功，并通过启动日志确认项目回到 `phone_s3_lcd_ev_board`。备份只适用于此次覆盖范围；如果以后修改其他区域，需另行备份。

原始备份目录不放入源码交付包，也不纳入 Git。

初次安装的较短备份 `original-factory-write-window.bin` 仍保留作历史记录；恢复当前版本必须使用上面的扩展备份。更新前的触屏游戏程序另存为 `game-desktop-before-buttons.bin`，可用于退回触屏版本，但不能代替原厂备份。
