# 星川夜市 · 场景与镜头

[高清画廊](Results/Night/index.html)可以离线打开，支持方向键切换七个机位。在「材质对照」中拖动分界线，分别查看干湿差异、水位变化、积水边界和镜头效果。[12 秒漫游短片](Results/Night/Night.mp4)采用 1280 × 720、24 帧 / 秒、H.264，无声。画廊静帧为 1920 × 1080 PNG。另见[左右同步慢放](Results/Night/Before-After.mp4)、[V5 原片](Results/Night/Night-V5.mp4)和 [V6 时间稳定性验证](V6.md)。

## 七个机位

| 独立预览编号 | 机位 | 建议观察 |
|---|---|---|
| 14 | [双环大道](Results/Night/avenue.png) | 环塔与月亮、高架列车、沿街广告和路面积水 |
| 15 | [低机位积水](Results/Night/puddles.png) | 左侧星川文字、粉色日落和车灯在水坑边缘的变化 |
| 16 | [斑马线](Results/Night/crossing.png) | 对向头灯、金属侧面、分段尾灯 |
| 17 | [尾翼与伞沿](Results/Night/coupe.png) | 轮毂、后窗、散热片和人行道灯 |
| 18 | [环塔月升](Results/Night/skyline.png) | 外挑的观景层、悬索、远处窗灯和双环塔 |
| 19 | [夜食街](Results/Night/market.png) | 暖帘、酒架、筷子、发光伞沿与店前湿铺装 |
| 20 | [高架线](Results/Night/rail.png) | 俯视轨道、建筑退台和沿路多块广告牌 |

## 场景内容

[CLNight.h](Plugins/CityLight/Source/CityLight/Public/CLNight.h)统一生成街道、七个机位、10 块可投影广告牌和高架电车。场景共有 3,936 个几何实例，另为 UE 留出 5 个天空盒表面。77 个局部灯光代理与大批只负责显示的自发光几何分开。每块接收面默认选两盏灯计算详细反射，共享照度场仍提供其他灯光的漫反射。

- [CLNeonKit.h](Plugins/CityLight/Source/CityLight/Public/CLNeonKit.h)定义定向盒、任意方向的梁与灯具。独立光线求交和 UE 实例变换使用同一组正交轴。
- [CLSpire.h](Plugins/CityLight/Source/CityLight/Public/CLSpire.h)生成环塔、错层楼群和远端立交。[CityLight5.ush](Plugins/CityLight/Shaders/CityLight5.ush)为 102 个建筑立面实例生成不同明暗的窗格，并在环塔背后绘制夜空。
- [CLArcade.h](Plugins/CityLight/Source/CityLight/Public/CLArcade.h)、[CLNightLife.h](Plugins/CityLight/Source/CityLight/Public/CLNightLife.h)和 [CLInterceptor.h](Plugins/CityLight/Source/CityLight/Public/CLInterceptor.h)分别搭建商铺、四个行人和近远两档车辆。行人是固定姿势。车流与列车的运动由离线漫游时间控制。
- [CityLight4.ush](Plugins/CityLight/Shaders/CityLight4.ush)继续处理路面、玻璃和金属。23 个主要遮挡体近似建筑、桥梁、灯杆与车身，细杆另走细遮挡缓存。没有为每个装饰件计算完整的反射和投影。窗灯或行人不会自动产生完整的几何倒影，动态遮挡和细线边缘仍可能有跳变。

## 如何区分技术效果和视觉包装

[直接着色](Results/Night/direct.png)保留 V4 着色、天空、材质压缩和原有雾化。[同机位展示图](Results/Night/avenue.png)及短片另用 [NightFilm.inl](Tools/NightFilm.inl) 加入基于可见深度的接触阴影、雾、三维雨丝、分层泛光和调色。静帧每像素 2 × 2 条视线。修复版视频每像素 3 × 3 条视线，连续镜头在快门时间内采样实际三维场景。雨丝随时间移动，水面坡度和雨滴环仍为静态。上述镜头效果没有增加到手机材质里。

[干地](Results/Night/dry.png)、[局部积水](Results/Night/patches.png)、[高水位](Results/Night/wet.png)及[覆盖图](Results/Night/coverage.png)使用 15 号机位，关闭额外镜头效果。青色是积水，棕色是潮湿区域，深灰是干地。高水位不会淹没整个地面。

## 运行与验证

先按 [README](README.md) 构建 UE 5.6 项目并重新执行 [build_materials.py](Tools/build_materials.py)。新项目会生成 12 个材质，含 M_CL5_Glow。按 Play 默认进入夜市。V 或触屏右下角切换机位，Y 在全景与水面之间切换，L 调节水位，R 比较 V3 与 V4，9 进入夜市，0 回原街道。UE 演示采用静态布景和固定机位，短片的连续运镜来自独立渲染器。

在 Windows 开发者 PowerShell 进入工程根目录。先编译预览程序，再根据需要重做静帧和视频。只有 MP4 需要可执行的 FFmpeg，若未加入 PATH，可传入 `--ffmpeg` 及其路径。

```powershell
.\Tools\run_lab.ps1
python Tools/render.py .work/avenue.png --scene 7 --view 14 --width 1920 --film
python Tools/night_gallery.py --stills
python Tools/night_gallery.py --movie --jobs 6
python Tools/night_gallery.py --movie --legacy --jobs 6
python Tools/night_gallery.py --audit
python Tools/night_comparison.py --folder .work/retest/Night
python Tools/night_video_check.py .work/retest/Night/Night-V5.mp4 .work/retest/Night/Night.mp4 --output .work/retest/Night/comparison.json
python Tools/water_gpu_check.py --night --output .work/retest/Night/gpu_check.csv
Copy-Item Results/Night/index.html .work/retest/Night/index.html
Copy-Item .work/retest/hlsl.txt .work/retest/Night/hlsl.txt
```

[场景检查](Results/Night/checks.txt)包含几何正交性、实例容量、灯光与遮挡缓存、七个视角的水线外残留和逐秒拓扑测试。[硬件回读](Results/Night/gpu_check.csv)在 Intel Graphics 的 D3D11 上以 640 × 360 测试了两机位和三个水位。保持照度场和选灯结果不变，关闭广告镜面贡献，全部六组无水铺装的变化像素数均为 0，有水区域仍可检出变化。[着色器检查](Results/Night/hlsl.txt)涵盖 16 个桌面 SM5 变体。

这些渲染来自工程的 C++ 参考程序。当前环境没有安装 UE 编辑器，未执行 UBT、编辑器材质构建、移动平台编译或手机真机测试。模型密度明显增加，旧街道的性能数据不能直接代表本场景。
