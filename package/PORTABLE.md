# RotaGimbal · Windows x64 便携包

适用于 Windows 10 / 11 x64 与 OBS Studio 33（Direct3D 11、SDR，已在 33.0.3 实测）。请先退出 OBS，解压后复制整个 `obs-rotaeno-gimbal` 文件夹到对应插件目录：

| OBS 类型 | 目标路径 |
| --- | --- |
| 常规安装 | `%ProgramData%\obs-studio\plugins\` |
| 便携版 | OBS 根目录下的 `plugins\` |

升级时直接覆盖原目录中的同名文件即可。启动 OBS 后，在视频来源的 **滤镜 → 效果滤镜** 中添加 **RotaGimbal 旋转稳定**；游戏内开启 **直播模式 → 使用 Stream Encoding V2** 并确保采集画面完整保留四角，最后在 OBS 主窗口选中该来源按 **Ctrl+F** 适配画布。

平板画面可选择 **平板** 以裁出中央游玩区，手机画面选择 **手机** 以保留原始横屏比例；若采集画面四周带有居中黑边，可选用 **按设备分辨率适配**。

手动卸载：先从 OBS 来源中移除滤镜并关闭 OBS，删除复制进去的 `obs-rotaeno-gimbal` 目录即可（通过 EXE 安装的版本请直接在 Windows「已安装的应用」中卸载）。

## Portable / Manual Installation (English)

Close OBS Studio and copy the entire `obs-rotaeno-gimbal` folder into `%ProgramData%\obs-studio\plugins\` (standard installation) or `plugins\` under your portable OBS root directory. Launch OBS, add **RotaGimbal** under your video source's **Filters → Effect Filters**, enable **Streaming Mode → Use Stream Encoding V2** in Rotaeno with all four corners visible, and press **Ctrl+F** on the source to fit the canvas.
