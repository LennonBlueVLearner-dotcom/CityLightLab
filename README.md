# 星川夜市 · CityLight V6 漫游稳定性修复

[观看修复版](Results/Night/Night.mp4) · [同帧慢放对比](Results/Night/Before-After.mp4) · [高清画廊和材质对照](Results/Night/index.html) · [稳定性实测](V6.md) · [场景与机位](NIGHT.md)

![星川夜市与环塔](Results/Night/avenue.png)

V6 在 V5 的夜市和 V4 水面上修复了换灯、受光面切换和列车循环造成的突闪。UE 的夜市 V4 模式默认开启 bStabilizeNight。V 循环七个机位，Y 直达低机位，0 切回原街道，9 返回夜市。高清图和短片由独立 C++ 程序生成，附加了离线镜头效果。可用[直接着色图](Results/Night/direct.png)核对基础材质。

## V4 积水反射

先打开 [V4 同机位对照和水区分布](Results/V4/compare.html)，或阅读 [V4 材质与实测](V4.md)。按 R 对比 V3 与 V4，按 L 依次切换全干、局部积水和高水位，按 Y 看近景。道路、大理石铺装和标线上的广告图案与亮斑只在积水范围内出现。默认双灯档最多叠加两幅图案，四灯档最多四层。

一个面向 UE 5.6 Mobile Forward 的城市照明实验。场景、选灯和材质算法都有源码。程序搭建一条带天桥、橱窗、广告牌、车辆和雨后路面的街道。下图由独立 C++ 参考程序生成，和 UE 共用场景及着色函数。

![局部积水只反射落在水中的广告片段](Results/V4/patch-v4.png)

**默认每块两灯，使用 Pavement 模式。** 路面与大理石按倒影位置选灯，其他表面按中心贡献选灯。按 B 可同时切换 V2 的三项效果，按 G 可查看 16 块多彩广告牌。需要重叠倒影时至少选择双灯。

本机没有找到 Unreal Editor，未执行 UBT、真实材质图生成、移动着色器编译或真机打包。已验证独立 C++ 核心、CPU 参考图与 Windows 桌面 HLSL。当前交付是源码原型，尚无 APK 或预生成的 uasset。

## 查看历史版本

[V3 滑动对照和 GPU 测时](Results/V3/compare.html)及 [V3 技术说明](V3.md)涵盖任意朝向、倒影叠加和细杆遮挡。旧版本文档中的默认设置和按键以对应版本为准。

### V2 结果

解压后打开[高清滑动对照页](Results/V2/compare.html)，可以切换九组配对，拖动画面或滑块。使用自己的广告图时，先用 [pack_signs.ps1](Tools/pack_signs.ps1) 打包，再把线性 TGA 指定给 UE 的 AtlasOverride 或独立预览的 --atlas 参数。步骤见[升级说明](UPGRADE.md)。

| 场景 | 优化前 | 优化后 |
|---|---|---|
| 街道整体 | [同素材、关闭三项](Results/V2/street-before.png) | [开启三项](Results/V2/street-after.png) |
| 仅接缝 | [原始分块](Results/V2/seam-before.png) | [共享照度与边缘过渡](Results/V2/seam-after.png) |
| 仅遮挡 | [漏光](Results/V2/screen-before.png) | [挡板生效](Results/V2/screen-after.png) |
| 仅图案 | [色光](Results/V2/wall-before.png) | [16 幅倒影](Results/V2/wall-after.png) |

## V1 留档

| 想检查的内容 | 对应文件 |
|---|---|
| 同机位、同曝光对比 | [最近两灯](Results/Street-Nearest.png) · [中心两灯](Results/Street-Centre.png) · [落点两灯](Results/Street-K2.png) · [混合两灯](Results/Street-Mobile.png) |
| 局部灯预算 | [一灯](Results/Street-K1.png) · [四灯](Results/Street-K4.png) · [全部 64 灯](Results/Street-All.png) |
| 材质、天气和车距 | [橱窗](Results/Glass.png) · [大理石与铁栏杆](Results/Marble.png) · [干路](Results/Street-Dry.png) · [白天](Results/Day.png) · [车辆靠近](Results/Street-Car.png) |
| 方法、先例、实验和限制 | [技术说明](DESIGN.md) · [合并误差](Results/pooled.csv) · [耗时分布](Results/timing.csv) |

全灯图和其他图采用同一套近似光源。以全灯图为参照可以测量选灯损失，不能检验物理真实性。

## 在虚幻引擎中启动

1. 准备 UE 5.6 的 C++ 开发环境。Windows 可将源码包解压至短英文路径，例如 `D:\CityLightLab`，避免 Android 构建工具的路径兼容问题。
2. 为 `CityLightLab.uproject` 生成工程文件，构建 Development Editor / Win64 下的 CityLightLabEditor，再打开工程。项目已声明 Python Editor Script Plugin 和 Editor Scripting Utilities。若编辑器提示启用插件，按提示重启。
3. 在编辑器的“文件 → 执行 Python 脚本”中运行 [Tools/build_materials.py](Tools/build_materials.py)。升级后也需运行一次。脚本在 `/Game/CityLight` 生成 M_CL4 的 1、2、4 档接收材质及夜市专用 M_CL5_Glow，同时保留旧版 M_CL2 和 M_CL3。等待编译完成，确认输出日志没有着色器错误。脚本在检测到同名外来资产或手改 Custom 代码时停止，避免覆盖。
4. 点击 Play。项目使用引擎自带的 Entry 地图，运行时由 [CityLightLabMode](Source/CityLightLab/CityLightLabMode.cpp) 生成相机和街区。编辑状态下街道为空是预期行为。若在自己的地图手动放置 CityLightDistrict，请使用自己的 GameMode，避免生成两条街。
5. 优先核对 Android Vulkan 移动预览，再做 Development 真机包。默认设置为 Mobile Forward、关闭 Mobile HDR 和移动端抗锯齿，材质采用 Opaque + Unlit。开发机桌面视口的色调映射、曝光与抗锯齿可能和移动端不同。

| 操作 | 键盘 | 触屏区域 |
|---|---|---|
| 开关路灯、广告牌、霓虹与楼窗、车灯 | 1、2、3、4 | 上半屏从左至右四等分 |
| 夜市、原街区、夜市七个机位、夜市低机位 | 9、0、V、Y | 夜市中点击右下区域循环机位 |
| 倾斜、双层、细杆、四层压力场景，返回街道 | 5、6、7、8、0 | PanelDemo，四层需要另按 K 选 Four |
| 对照 V3 / V4，切换至 V2 或返回，切换细遮挡 | R、T、F | bUseWaterV4、bUseV3、bFineShadows |
| 循环湿度 0、0.6、1，在水面近景与全景之间切换 | L、Y | Wetness 属性，近景使用键盘 |
| 切换昼夜、干湿、原街区车辆行驶或暂停、循环机位 | D、W、空格、V | 下半屏从左至右四等分 |
| 三项一起切换，或分别切换接缝、遮挡、图案 | B、J、O、P | 通过 Actor 的 Effects 属性指定 |
| 切换广告墙、在广告墙中增减挡板 | G、H | bGallery、bBarrier |
| 预算依次为 2、4、1 | K | 通过 Actor 的 Budget 属性指定 |
| 混合、最近、中心、完整落点 | M | 通过 Actor 的 Picker 属性指定 |

按键由演示 GameMode 处理，Play 后让视口获得焦点。触屏使用单指按下的位置，没有额外 UI。停驶时镜头和灯光没有变化，插件跳过重选和上传。切换预算会首次加载另一材质，测量时请先预热。

### 迁入现有项目

复制 [Plugins/CityLight](Plugins/CityLight) 和材质构建脚本到 C++ 项目，启用插件，在目标项目执行脚本。将 [DefaultGame.ini](Config/DefaultGame.ini) 中的 `+DirectoriesToAlwaysCook=(Path="/Game/CityLight")` 合并进目标项目的打包设置，避免只通过字符串加载的材质漏打包。不要用演示项目的配置文件覆盖现有项目。

街区 Actor 可平移，旋转应为零、缩放为一。坐标使用相对 Actor 的米，UE 位置使用厘米。需要替换街道时，在模块依赖中加入 CityLight，派生 ACityLightDistrict 并重写 Populate。示意代码如下，场景每次刷新前会清空计数。

```cpp
void AMyDistrict::Populate(cl::Scene& S)
{
    using cl::V;
    S.Box(V(4,0,-.1f), V(4,4,.2f), cl::Road, V(.07f,.08f,.09f), cl::Base);
    S.Box(V(6,2,3), V(.1f,1,.1f), cl::Glow, V(.1f,3,6), cl::Neon);
    S.Lamp(V(6,2,3), V(0,.5f,0), .1f, V(.1f,3,6), 12, V(), cl::Neon);
}
```

`Box` 传入中心、全尺寸、表面类型、线性 RGB 和灯组。`Lamp` 传入中心、半轴、发光半径、线性 RGB、作用距离、聚光方向和灯组。聚光方向为零时使用线段，半轴也为零时使用点光。非零方向切换为圆锥车灯。发光几何与灯光代理分别登记，这样远楼数百个窗格可以只显示颜色。

组件支持旋转广告面、任意方向的实例盒与梁，不能直接接管任意已有网格、原生 PointLight 或透明材质。自定义内容请保持运行时实例数量、类型、车辆分组和灯光顺序稳定，修改外部参数后调用 InvalidateLighting。拓扑变化请重建 Actor。接入精细网格可直接复用 [CLCore.h](Plugins/CityLight/Source/CityLight/Public/CLCore.h) 的 Rect、choose 和 pack，再自行传入接收面、实例数据与材质。

## 无需 UE 的复现流程

Windows 下使用 Python 3.10+ 和任一 C++17 编译器。无需 pip 包。在项目根目录的开发者 PowerShell 中运行下列命令。若 Zig 不在 PATH，可向脚本传入 `-Zig` 和其绝对路径。

```powershell
.\Tools\run_lab.ps1 -Pictures
python Tools/study_v4.py --gpu --viewer --draws 16 --prime 224 --pairs 48
python Tools/timing.py
python Tools/render.py .work/retest/Day.png --day 1 --width 1280
python Tools/render.py .work/retest/NoCar.png --mask 15 --k 2
```

默认输出写入 `.work/retest`，保留交付时的 Results 数据。Linux 或 macOS 可自行构建独立参考程序，桌面 D3D 检查仅在 Windows 执行。

```sh
mkdir -p .work
c++ -O3 -std=c++17 -IPlugins/CityLight/Source/CityLight/Public Tools/preview.cpp -o .work/preview
python3 Tools/verify.py --exe .work/preview
python3 Tools/render.py .work/street.png --exe .work/preview --policy 3 --k 2
```

| render.py 参数 | 含义 |
|---|---|
| --k | 1、2、4 为对应预算。仅 V1 的 --flags -1 可搭配 --k 0 生成全灯参考 |
| --flags | -1 为 V1。7 为 V2。63 为 V3 完整计算对照。127 为 V3 优化版。默认 255 为 V4，511 为 V4 水区分布 |
| --scene | 0 街道，1 广告墙，2 带挡板，3 倾斜，4 双层，5 细杆，6 四层。1 到 6 配 --view 8。7 为星川夜市，配 --view 14 到 20 |
| --film | 夜市离线镜头效果，需配 --scene 7 和默认的 --flags 255 |
| --atlas | 可选，读取 pack_signs.ps1 输出的线性 TGA，替换正面与倒影 |
| --policy | 0 最近、1 中心、2 完整落点、3 路面与大理石落点 |
| --mask | 默认 31，依次扣除 2、4、8、16 可关闭路灯、广告、霓虹、车灯 |
| --view | 0 到 8 对应 UE 的九个常规镜头。5 街道俯视，8 广告墙。近景可用 10 双层、11 细杆、12 街道、13 倾斜牌面 |
| --wet、--day | 默认 1 和 0，均可在 0 到 1 间调整。V4 湿度 1 表示高水位，高处仍然干燥 |
| --car、--exposure | 主车车头的 X 坐标（米）与亮度倍率，默认 9 和 1 |
| --width、--ss | 宽度与每边采样数，默认 1280 和 2。V2 对照使用 1440 和 2，V1 主要图像使用 1600 和 3 |

CPU 图像采用每个子像素的独立可见性测试、线性合成、软压缩和 sRGB 编码。每张图从空历史开始。这里的采样率仅用于离线观察，UE 工程没有启用同等级的超采样。

## 许可

本项目的原创代码、文档和示例采用 [MIT + NO CLAUDE 1.0](LICENSE)（`LicenseRef-MITNC-1.0`）。再分发时请保留版权声明和许可全文，遵守第 2 条对 Anthropic 等主体的限制。Unreal Engine、引擎资源和第三方内容仍受各自的许可条款约束。
