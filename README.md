# RotaGimbal

用于 OBS Studio 的《旋转音律》（Rotaeno）实时画面旋转校正与动态模糊背景滤镜。

**简体中文** · [English](README.en.md)

![Windows x64](https://img.shields.io/badge/Windows-x64-0078D4)
![OBS Studio 33](https://img.shields.io/badge/OBS_Studio-33-302E31?logo=obsstudio)
![GPL-3.0-or-later](https://img.shields.io/badge/License-GPL--3.0--or--later-blue)

将滤镜挂载到 OBS 的 Mobcam 或其他视频采集源上，即可根据《旋转音律》直播模式输出的四角色块实时稳住游玩画面，并生成不随画面旋转的动态模糊背景与设备圆角边框。支持平板与手机通过 Moblin + Mobcam（USB）或采集卡送画。

![RotaGimbal 效果预览](docs/preview.jpg)

## 功能说明

- **实时旋转校正**：解码直播模式（Stream Encoding V2）四角色块，内置单帧异常跳变抑制与四角采样调试视图。
- **固定方向动态模糊背景**：实时从当前输入画面生成高斯模糊背景，采样方向固定在 OBS 画布上，不随前景画面旋转；可调节模糊强度、圆环、圆内暗化、圆外染色与设备圆角边框。
- **平板与手机比例适配**：平板模式可在读取四角色块后裁去游戏内上下黑边，仅保留中央游玩区；手机模式保留完整横屏比例。支持自动去黑边、按设备分辨率居中适配和手动裁切。
- **纯 GPU 管线**：基于 OBS Direct3D 11 着色器完成边缘检测、角度解码、降采样模糊与合成，运行时无需回读 CPU。

## 下载与安装

前往 [**Releases**](../../releases) 下载对应构建。插件适用于 Windows 10 / 11 x64 与 OBS Studio 33（Direct3D 11、SDR，已在 OBS 33.0.3 实测）。

| 文件 | 说明 |
| --- | --- |
| `RotaGimbal-*-Win64-Setup.exe` | 安装版。退出 OBS 后运行，可在 Windows「已安装的应用」中卸载 |
| `RotaGimbal-*-Win64.zip` | 便携包。退出 OBS 后解压，复制整个 `obs-rotaeno-gimbal` 文件夹到插件目录 |
| `RotaGimbal-*-source.zip` | 对应版本的源码、测试与打包脚本 |

常规安装的插件目录为 `%ProgramData%\obs-studio\plugins\`，便携版 OBS 为程序根目录下的 `plugins\`。升级时关闭 OBS 后直接覆盖安装或替换 `obs-rotaeno-gimbal` 目录即可，已有滤镜配置会自动保留。安装程序未附带代码签名，可对照发布页的 SHA-256 清单校验文件完整性。

## 使用方法

1. 在《旋转音律》设置中开启 **直播模式**，并勾选 **使用 Stream Encoding V2**（详见[官方直播说明](https://www.rotaeno.com/streaming)）。
2. 将完整横屏画面输入 OBS（例如用 Moblin 通过 USB 推流至 **Mobcam**）。注意采集源与前置滤镜不要裁掉或遮挡画面四角。
3. 右键视频来源，依次点击 **滤镜 → 效果滤镜 → ＋ → RotaGimbal 旋转稳定**；回到 OBS 主窗口选中该来源，按 **Ctrl+F** 适配画布尺寸。
4. 默认参数即可应付常见场景。若画面角度抖动或不跟随转动，可临时勾选「检查四角采样」并旋转设备观察色块状态（绿：正常识别；黄：沿用上一帧角度；红：无法识别；0° 时可能呈全黑），确认无误后关闭该选项。

| 输入画面 | 设备类型 | 设备画面范围 |
| --- | --- | --- |
| 平板原生横屏（如 1920 × 1440） | 平板 | 完整输入，默认裁出中央游玩区 |
| 手机原生横屏（如 2532 × 1170、1920 × 1080） | 手机 | 完整输入，保留手机横屏比例 |
| 设备画面居中嵌在 16∶9 画布内 | 按实际设备选择 | 优先尝试自动识别黑边；识别不准时改选「按设备分辨率适配」并填入设备原生宽高 |
| 四周黑边不对称 | 按实际设备选择 | 手动裁去外部黑边，确保保留设备四角 |

「自动」设备类型会根据去除外部黑边后的画面长宽比区分平板与手机；个别宽屏平板若被识别为手机，手动指定为「平板」即可。转动设备时如果希望看到更多画面边缘，可适当调小「前景缩放」。

## 构建与开发

[构建与打包](BUILD.md) · [测试与验证](TESTING.md) · [更新日志](CHANGELOG.md)

提交画面或角度识别相关 Issue 时，建议附上 OBS 版本、设备与采集源分辨率、滤镜参数截图，以及一段保留完整四角色块的原始录屏。

## 相关项目与致谢

本项目为第三方非官方 OBS 插件，源码基于 [GPL-3.0-or-later](LICENSE) 协议发布。

- 类似实现与参考：
  - [linnaea/obs-rotaeno-stablizer](https://github.com/linnaea/obs-rotaeno-stablizer)：早期的《旋转音律》OBS Lua 旋转稳定滤镜脚本
  - [paoda/rota-stabilizer](https://github.com/paoda/rota-stabilizer)：桌面端旋转稳定工具，本项目参考了其模糊背景与圆环构图设计
- 协议与采集生态：
  - [Rotaeno 官方直播说明](https://www.rotaeno.com/streaming)：公开了 Stream Encoding V2 四角色块角度编码规则
  - [Moblin](https://github.com/eerimoq/moblin) 与 [Mobcam](https://github.com/eerimoq/mobcam)：iOS / iPadOS USB 屏幕采集与传输方案
