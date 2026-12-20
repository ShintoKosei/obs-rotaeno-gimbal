# 测试与验证

## 运行集成测试

在源码根目录执行：

```powershell
.\build.ps1 -Tests
```

`rota-test.exe` 直接调用本机 `libobs` 与 Direct3D 11 渲染测试帧，不会启动 OBS 前端，也不会读写用户的 OBS 场景、配置或推流设置。测试过程中会刻意传入一次越界裁切参数来验证回退逻辑，日志里出现一条 `Invalid crop or unavailable GPU pass` 属预期现象，最终输出 `PASS` 且退出码为 `0` 即为通过。

## 测试环境与覆盖项

基准环境：Windows x64、OBS Studio 33.0.3、Direct3D 11、GeForce RTX 4090（主画布与输出 3840 × 2160 @ 60 fps，SDR Rec.709 有限范围 NV12）。

| 测试项 | 覆盖内容与结果 |
| --- | --- |
| 模块与生命周期 | `obs-rotaeno-gimbal` 目录加载、中英文显示名、`.effect` 着色器编译、滤镜实例创建与销毁 |
| 旋转精度与跨零点 | 67 帧整圈旋转、359°/0° 边界环绕、同帧重复渲染复用；960 × 540 回读中心最大偏差约 0.23 px |
| 比例与黑边适配 | 1920 × 1440 平板、2532 × 1170 手机、带上下/左右/四周黑边的 1920 × 1080 输入、非对称手动裁切与动态分辨率切换 |
| 容错与断流保护 | 单帧高位误码、连续无效色块、信号中断与恢复、反向旋转、静态微调及 2 × 2 小色块采样 |
| 背景与视觉参数 | 背景在前景旋转时保持画布固定采样区域、随输入画面实时更新；模糊强度、染色、透明背景与平板游玩区裁切 |
| OBS 媒体源与 Mobcam | 真实 `obs-ffmpeg` 媒体源循环解码 H.264 测试片（480/480 帧方向正确）；向隐藏的 Mobcam 1.0.0 来源投送 120 帧 NV12 测试流全部通过 |
| HEVC 压缩往返 | 1920 × 1440 @ 12 Mbps HEVC（CUDA 解码 NV12）中心最大偏差约 0.32 px；5 × 5 小色块在 4 / 6 / 10 / 14 Mbps 四档码率下各跑 300 帧，1080p 输出箭尖水平偏移均 `< 0.9 px`（阈值 1.2 px） |
| 4K 合成负载 | 3840 × 2160 @ 60 fps 预热后连续提交并合成 1,800 帧（30 秒），满帧 60.00 fps，渲染丢帧 0 |
| 安装与升级脚本 | 隔离目录模拟覆盖升级与卸载，核对所有分发文件 SHA-256，确认卸载不误删同目录无关文件 |

注：编码压缩测试的精度受编码器配置与色块尺寸影响，实际直播或录屏时建议尽量保持设备原生分辨率并避免四角被缩放裁切。

## 可选：HEVC 编解码与 Mobcam 联调脚本

需要本机装有支持 HEVC 的 FFmpeg，运行期间约占用 2 GB 临时磁盘空间（默认自动清理原始帧，加 `-KeepRaw` 可保留）：

```powershell
.\tools\verify-codec.ps1 -ObsRoot 'A:\Program Files\obs-studio' -FFmpeg 'C:\tools\ffmpeg.exe' -Nvidia -Mobcam -PerformanceFrames 1800
```

- 不加 `-Nvidia` 时改用 `libx265` 与软件解码。
- 指定 `-Mobcam` 时会从 OBS 插件目录加载已安装的 `mobcam.dll`，创建临时隐藏来源注入解码帧，不影响现有场景配置。
- `-PerformanceFrames` 为 `0`（默认）时跳过帧率基准测试。

## 生成独立校准测试片

如需导出可视化的旋转校准测试视频（480 帧中间裸数据约占 12 GB），可在源码目录运行：

```powershell
$project = $PWD.Path
$runtime = 'A:\Program Files\obs-studio\bin\64bit'
$ff = (Get-Command ffmpeg.exe).Source
$exe = "$project\build\Release\rota-test.exe"
$plugins = "$project\build\plugins"
$out = "$project\build\compass"
New-Item -ItemType Directory -Force -Path $out | Out-Null
$old = $env:PATH
Push-Location $runtime
try {
    $env:PATH = "$runtime;$old"
    & $exe $plugins $out --compass "$project\tests\compass.effect" 480 10
    & $ff -n -f rawvideo -pix_fmt rgba -s 1920x1440 -r 60 -i "$out\input.rgba" -vf 'scale=out_color_matrix=bt709:out_range=tv,format=yuv420p' -c:v libx264 -preset veryfast -crf 14 -g 120 -colorspace bt709 -color_trc bt709 -color_primaries bt709 -color_range tv -movflags +faststart "$out\compass.mp4"
    & $ff -n -i "$out\compass.mp4" -pix_fmt nv12 -f rawvideo "$out\compass.nv12"
    & $exe $plugins $out --clip "$out\compass.nv12" 0
    & $ff -n -f rawvideo -pix_fmt rgba -s 1920x1080 -r 60 -i "$out\output.rgba" -c:v libx264 -crf 16 -pix_fmt yuv420p "$out\stabilized.mp4"
} finally {
    Pop-Location
    $env:PATH = $old
}
```

`--compass` 末尾两个参数分别为总帧数与四角色块像素边长（输入画面为带上下黑边的 1920 × 1440 平板布局，色块位于四角）。
