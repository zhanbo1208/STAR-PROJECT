# 花园与装配泊位

[查看四张建模参考图和生成提示词](../ArtSource/Concepts/Tideport/Botanical/Prompts.md) · [站点路线及基础建模](TideportStations.md)

## 观察路线

在 Windows 开发版按 **F10** 搜索 `Tideport`。沿线也能步行和乘车到达。

- 从银杏水街乘西窗线到 L03。上楼后从临窗果槽和果饮台之间走到站厅另一端，再回头看入口上方的茶廊、悬挂站牌和树影。沿种植槽可近看铜管、阀轮、花丛和树皮。
- 回 L01 走下层换乘廊，廊尾右转上坡到 A 站。换乘廊花槽在扶手上方。站台侧厅有三座可以进入的悬空温室、弧形木椅和玉兰花池。往玻璃花园阅读区走，沿窗还有木格藤架。
- 从 A 站进车后按 **F** 去 B 站。穿过窑市食档，沿货运方向的指示到总装船坞。看完全船后沿连桥抵达近船侧廊，在靠窗扶手旁向左看管束和吊车，向右看船首。
- 灯庭的回廊、子午仪的书廊、潮池的水生植物和静湾的阅读区也有新的种植层。[果庭二层茶廊和三座悬空温室](TideportUpper.md) 已有步行入口。船体和吊机仍属于景观。

## 制作与更新

新的模型随项目提交时应一起保留 `ArtSource/OrbitalStation/City/Ginkgo` 和 `Content/Survey/OrbitalStation/City/Ginkgo` 的对应资产。游戏无需执行美术工具。所有位置沿用米制局部坐标。

| 资源 | 用途 |
| --- | --- |
| [Botanical.py](../Tools/StationCity/Botanical.py) | 橘树、白玉兰、两种花丛、树蕨、垂藤和鸢尾，叶片与花瓣具有连续曲面及独立的纹理坐标 |
| [Tideport.py](../Tools/StationCity/Tideport.py) | 两侧茶廊、果饮台、温室、弧形座椅、站牌、船壳及观景侧廊 |
| [UpperGardens.py](../Tools/StationCity/UpperGardens.py) | 双段楼梯、二层茶席、横廊、穹顶、连桥和种植台 |
| [Promenades.py](../Tools/StationCity/Promenades.py) | 换乘廊墙面花架、玻璃花园步道和窑市门面 |
| [Berth.py](../Tools/StationCity/Berth.py) | 泊位承重拱架、船底托架、检修层、桥式吊车与滑轮 |
| [DeckSun.py](../Tools/StationCity/DeckSun.py) | 在楼面与种植模型导出后，用光线投射记录透光度。图集左半对应站厅，右半对应二层。红、绿通道分别对应果庭和 A 站，蓝、透明度通道记录花池等物体与地面的接触阴影 |
| [GinkgoShader.py](../Tools/StationCity/GinkgoShader.py) | `M_Tideport` 处理石材、木纹、釉彩和金属。`M_TideportLeaves` 处理双面透光叶片。`M_TideportDew` 处理温室玻璃 |
| [TideportHalls.cpp](../Source/StarProject/TideportHalls.cpp) | 放置与甲板一起移动的植物、光源和街面。两处水面仅反射附近指定物件 |

大树和花池的相对位置固定。移动树木、修改其形状或调整顶窗后，需同步修改 `DeckSun.py` 的实例位置并重新生成 `T_TideportSky.tga`。场景中的物件仍由实时灯光照亮。该遮光图用于果庭和 A 站的石材地面与二层木地板，不会跟着时钟改变太阳位置，B 站不会出现玉兰树投影。

以下命令在已有基础街区和站厅资产的工作区运行，使用 Blender 5.3 和 UE 5.8.4。更新美术资产前关闭占用项目资产的编辑器。

计入原有模型的重建，共 22 组网格。命令中的导入开关会更新独立材质和采光纹理。

```powershell
$engine = 'E:/UNREAL ENGINE/UE_5.8'
$blender = 'C:/Program Files/Blender Foundation/Blender 5.3/blender.exe'
$parts = 'Citrus Magnolia Marigolds Hydrangeas TreeFern Garland WaterIris FruitCourt PlatformWing Orangery FruitLoft TeaHouse SkyPods Fanlight Kilns Colonnade Bazaar Arbor Liner KeelDock HullFit KeelWalk'.Split(' ')
& $blender --background --factory-startup --python-exit-code 1 --python Tools/StationCity/Tideport.py -- @parts
if ($LASTEXITCODE) { throw 'Mesh export failed' }
& $blender --background --factory-startup --python-exit-code 1 --python Tools/StationCity/DeckSun.py
if ($LASTEXITCODE) { throw 'Daylight export failed' }
& ./BuildEditor.ps1 -EngineRoot $engine
if ($LASTEXITCODE) { throw 'Editor build failed' }
$include = ($parts | ForEach-Object { 'Ginkgo' + $_ }) -join ','
& "$engine/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$PWD/StarProject.uproject" "-ExecutePythonScript=$PWD/Tools/StationCity/ImportArt.py" -unattended -nullrhi -nosplash -NoAudio -Ginkgo -FixturesOnly -GardenSurfaces "-BlockSet=$include"
```

核对日志中的 `MERIDIAN_BLOCKS_COMPLETE 22`。只改程序或调灯时不需要重新导入模型。原有的基础站厅导入流程见[站厅重建](TideportStations.md#重建)。

## 实拍与回归测试

在开发版使用独立测试存档。美术相机仅用于实拍，路线使用角色移动与上下车操作。

```powershell
$base = (New-Item -ItemType Directory -Force Build/TideportGardens).FullName
& ./PackageWindows.ps1 -EngineRoot $engine -ArchiveDirectory "$base/Final"
if ($LASTEXITCODE) { throw 'Packaging failed' }
$game = "$base/Final/Windows/StarProject.exe"
foreach ($case in 'TideportViews','GinkgoRide','GinkgoExchange','StationCityWalk') {
    $out = "$base/Review/$case"
    $flags = @("-UserDir=$out/Profile", "-SurveyTestProfile=Garden$case", '-nosound')
    if ($case -eq 'TideportViews') { $flags += '-Botanical' }
    if ($case -in 'GinkgoRide','GinkgoExchange') { $flags += '-TideportWalk' }
    if ($case -eq 'GinkgoRide') { $flags += '-WestCall' }
    & ./Tools/StationLife/Run.ps1 -Game $game -Case $case -OutputDir $out -SimFps 24 -Extra $flags
    if ($LASTEXITCODE) { throw "$case failed" }
}
node Tools/StationCity/CompareStations.cjs "$base/Review/TideportViews" "$base/Gardens.html" --botanical "Build/TideportStations/Captured"
```

最后一个参数是上一版实拍目录。没有旧图时可省略，页面仍能切换概念图和实景。对照页嵌入原图和游戏原始截图，可离线打开。
