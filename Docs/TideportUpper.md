# 果庭茶廊和悬空温室

[四张概念图和生成提示词](../ArtSource/Concepts/Tideport/Upper/Prompts.md) · [站厅与沿线其他区域](TideportGardens.md)

## 从站厅走上去

![二层步行示意](TideportUpper.svg)

| 入口 | 步行方向 | 可以走到的地方 |
| --- | --- | --- |
| 西窗线 L03 果庭 | 从站台上至果庭，走向圆形果饮台旁的“茶廊 2F ↑”标牌。沿两段木梯上楼，转到纸灯下 | 穿过茶席和茶柜之间的过道，到尽头转入横廊，沿长凳走到靠窗一端。原路可回站厅 |
| 跨区线 A 玻璃花园 | 在站厅玻璃墙旁找“温室 ↑”。上两段浅色石梯，沿横桥走到分岔路牌 | 面对分岔处路牌，左转通往玉兰树和弧形座椅，右转穿过蕨园到靠大钟的育苗室。沿连桥回到横桥，即可下楼 |

在 Windows 开发版按 **F10** 搜索 `Tideport`，选择 `L03 Orchard Court` 或 `A Glass Garden` 可从对应站厅参观。两处上层随各自站厅运动，步行时无需切换场景。茶具、书本、座椅和育苗设备供近看。

## 模型与光照

- [楼梯和内装](../Tools/StationCity/UpperGardens.py) 使用本层站厅的米制坐标。茶廊地面高 5.95 米，34 级木梯分成两段。三座温室地面均高 5.32 米，32 级石梯连接 1.76 米宽的连桥。
- 斜面由 [Blocks.py](../Tools/StationCity/Blocks.py) 导出。每段梯使用跨越各踏步中点的连续凸包。导入时只对 `FruitLoft` 和 `Orangery` 采用简单碰撞承接复杂查询。脚底跟随坡度的上限仅对带 `GardenStair` 标记的网格提高。移动扶手、门洞或平台后，应重新跑步行测试。
- [玻璃和通行开口](../Source/StarProject/StationCity.cpp) 与 [植物和灯光](../Source/StarProject/TideportHalls.cpp) 使用相同的站厅坐标。两端温室各留一个门洞，中间温室两侧开门。三座穹顶与育苗罩使用 `M_TideportDew`。
- [DeckSun.py](../Tools/StationCity/DeckSun.py) 按建成的模型投射光线。站厅和二层分别使用贴图左半和右半，随站厅旋转保持定位。改树木分布或楼面后重新烘焙，连同材料和贴图一起导入。照明结合固定方向的透光纹理与实时局部光源。

## 复现

在仓库根目录运行，变量指向本机 Blender 5.3 和 UE 5.8 编辑器。开始导入前先退出正在查看这些资产的实例。

```powershell
$parts = 'FruitCourt','FruitLoft','TeaHouse','Orangery','SkyPods'
& $blender --background --factory-startup --python-exit-code 1 --python Tools/StationCity/Tideport.py -- @parts
& $blender --background --factory-startup --python-exit-code 1 --python Tools/StationCity/DeckSun.py
$set = ($parts | ForEach-Object { "Ginkgo$_" }) -join ','
& $editor "$PWD/StarProject.uproject" "-ExecutePythonScript=$PWD/Tools/StationCity/ImportArt.py" -Ginkgo -FixturesOnly -GardenSurfaces "-BlockSet=$set" -nullrhi -unattended -NoAudio
```

`StarProject.Orbit.UpperWalk.Tea` 与 `StarProject.Orbit.UpperWalk.Sky` 各自从站厅地面起步，以移动和视角输入完成往返。测试检查相对站厅的眼高、所在重力区和两段坡面的连续接地。

```powershell
$game = "$PWD/Build/TideportUpper/Final/Windows/StarProject.exe"
& $game '-ExecCmds=Automation RunTests StarProject.Orbit.UpperWalk' '-TestExit=Automation Test Queue Empty' -log
& ./Tools/StationLife/Run.ps1 -Game $game -Case TideportViews -OutputDir Build/TideportUpper/Captured -Width 1920 -Height 1080 -SimFps 30 -Extra @('-UpperViews')
node Tools/StationCity/CompareStations.cjs Build/TideportUpper/Captured Build/TideportUpper/Upper.html --upper
```
