# 构建与打包

## 环境要求与构建

需要 Windows 10/11 x64、OBS Studio 33（64 位，默认按 33.0.3 检出头文件）、Visual Studio 2022 / 2026（C++ 桌面开发工作负载）、CMake 3.24+（可使用 VS 自带版本）以及 Git。

在源码根目录打开普通权限的 PowerShell：

```powershell
.\build.ps1 -Tests
```

脚本会自动从注册表或默认安装路径定位 OBS（目录内需包含 `bin\64bit\obs.dll`）。若 OBS 安装在自定义路径，可通过 `-ObsRoot` 指定：

```powershell
.\build.ps1 -ObsRoot 'A:\Program Files\obs-studio' -Tests
```

首次运行会从 [obsproject/obs-studio](https://github.com/obsproject/obs-studio/tree/f2aa9ce69caa7239ef26660b5889de4f53d9880e) 稀疏检出 `33.0.3` 标签下的 `libobs` 与 `deps/w32-pthreads` 头文件（校验提交号），再由本机 `obs.dll` 导出表直接生成链接所需的 `obs.lib`。若本地已有对应版本的 OBS 源码，可传入 `-ObsSource 'D:\src\obs-studio'` 离线构建。打包产物不包含任何 OBS 运行库。

补充说明：

- 默认构建目录为 `build`，插件安装树输出至 `build\plugins\obs-rotaeno-gimbal`（含 `obs-rotaeno-gimbal.dll` 与 `data` 目录），不会改动系统中已安装的 OBS 插件。手动安装时将该文件夹复制到 `%ProgramData%\obs-studio\plugins` 即可。
- `-Tests` 需要桌面图形会话与可用的 Direct3D 11 显卡；仅编译插件时可省略该参数。
- 不要把 `-Stage` 指向混有其他第三方插件的目录，测试宿主会按 OBS 33 插件目录结构加载其中的模块。
- 若本机已配好标准 `libobs` CMake 开发包，也可不传 `OBS_ROOT` 与 `OBS_SOURCE_DIR`，直接走 `find_package(libobs CONFIG REQUIRED)`。

## 实现简述

1. **滤镜输入**：注册 `OBS_SOURCE_TYPE_FILTER` 视频效果滤镜，将上游来源（Mobcam/媒体源等异步 YUV 源、常规纹理源或前置滤镜输出）按原生分辨率渲染到内部纹理。
2. **黑边与比例识别**：自动黑边检测在 64 × 32 网格上采样边缘并做两级归约，优先采信有效的原始四角；完整输入、手动裁切和按设备分辨率居中适配会跳过网格搜索。四角色块坐标始终在平板中央游玩区裁切前确定。自动设备模式将去黑边后宽高比 `<= 1.64` 的画面视为平板，其余视为手机，可手动覆盖。
3. **角度解码与跳变抑制**：按左上、右上、左下、右下四个色块的 RGB 通道依次读取 12 位角度编码（步进 `360° / 4096 ≈ 0.08789°`）。默认向内偏移 1 px 取 3 × 3 均值；开启异常保护后，遇到可疑采样会再用靠外的 2 × 2 区域复核。超过约 35° 的单帧孤立大跳变需经下一帧确认后才生效。
4. **模糊与合成**：解码出的角度与状态保存在乒乓切换的 1 × 1 浮点纹理中。背景先逐级降采样再执行 6 次交替高斯模糊，并在固定画布坐标系下采样；前景与圆角边框按校正角做逆向映射，最终使用预乘 Alpha 合成。
5. **零回读复用**：同一视频帧时间戳在多处预览渲染时直接复用角度分析与模糊纹理，常规运行全程不向 CPU 回读像素或角度（仅测试宿主在断言时回读输出纹理）。

## 目录结构

| 路径 | 说明 |
| --- | --- |
| `src/filter.cpp` | OBS 模块注册、滤镜属性面板、纹理生命周期与渲染调度 |
| `data/rota.effect` | 边缘检测、色块解码、异常保护、高斯模糊、合成与调试视图着色器 |
| `data/locale/` | 简体中文（`zh-CN.ini`）与英文（`en-US.ini`）界面文案 |
| `tests/integration.cpp`、`tests/*.hpp` | 基于 libobs 的集成测试、异步视频模拟与离线 Mobcam 测试 |
| `tests/compass.effect` | 生成带 V2 四角色块的标准方向测试画面 |
| `tools/verify-codec.ps1` | 可选的 HEVC 编解码往返精度与帧率基准脚本 |
| `package/setup.iss` | Inno Setup 安装与卸载脚本 |
| `tools/release.ps1` | 构建安装包、便携 ZIP、源码包与 SHA-256 校验清单 |

## 制作发布包

打包 EXE 安装程序需要 [Inno Setup 6.7+](https://jrsoftware.org/inno-setup/downloads)（若 `ISCC.exe` 已在 `PATH` 中可省略 `-Iscc` 参数）：

```powershell
.\build.ps1 -Tests
.\tools\release.ps1 -Iscc 'C:\Path\To\Inno Setup 6\ISCC.exe'
```

`release.ps1` 会核对编译产物 `obs-rotaeno-gimbal.dll` 的版本号与 `CMakeLists.txt` 是否一致，并在 `dist\` 下输出 `RotaGimbal-*-Win64-Setup.exe`、`RotaGimbal-*-Win64.zip`、`RotaGimbal-*-source.zip` 和 `RotaGimbal-*-SHA256SUMS.txt`。

仓库已配置 GitHub Actions 自动化构建与发布：推送到 `main` 或发起 Pull Request 时会自动执行编译与打包校验；推送与 `CMakeLists.txt` 版本一致的标签（如 `v1.0.0`）或在 Actions 页面手动触发 Release 工作流即可自动构建并发布 GitHub Release（含安装程序、便携包、源码包、SHA-256 校验清单及公开仓库的 Build Provenance 证明）。

测试细节见 [TESTING.md](TESTING.md)，使用说明见 [README.md](README.md)。
