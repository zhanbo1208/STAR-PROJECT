# 潮汐港 · 站厅与港区

站心保持在主城上空 220 km。生活区和轨道随居住环转动，主轴与 Dock 01 保持固定。[原始概念图](../ArtSource/Concepts/Tideport/Stations/index.html)中的十处空间沿[西窗线和跨区线](GinkgoLine.md)展开。银杏水街仍作为出发点。

果庭、玻璃花园与船坞的最新模型、采光、沿途绿化及新增实拍机位见[花园与装配泊位](TideportGardens.md)。

## 从银杏水街走一圈

1. 从 01 站厅下楼到 L01，车未到时按 **F** 呼车。等两道门完全打开后走进车厢，用数字行 **2–5** 选站。出站沿金线走，上楼后穿过雨棚。
2. 在静湾乘车按 **1** 回银杏。下车面对导览图向右，横过通道，直行进入下层换乘廊。沿青色箭头走到廊尾，右转上坡进 A 站。站台旁的双层挑高空间是温室，呼车面板在入口侧。
3. 从 A 站上车按 **F**，到 B 站下车。在站台对面找高架钟和窑市站牌，进入餐饮区。从横廊回到市场，沿货运方向走向船坞看台。返程从 B 站乘车回 A 站。
4. 从生活区经灯庭去 Lift 01，乘梯抵达中央大厅。往 Dock 01 沿引导线穿过收发舱，接驳船在廊桥侧窗外。进入气闸按 **G** 降压，反向进站按 **F** 增压。

## 对照场景

Windows Development 版按 **F10** 搜索 `Tideport` 可在十处位置落地。搜索 `Ginkgo` 可回水街或 L01。以下名称对应 **F10** 菜单和 `TideportViews` 生成的实拍。

| 场景 | 搜索名称 | 观察点 | 实拍文件名 |
| --- | --- | --- | --- |
| L02 子午仪 | Meridian Observatory | 看悬吊仪器上的刻度，从书架侧的楼梯走上二层 | Transit、L02、Gallery |
| L03 果庭 | Orchard Court | 从种植床间走到果饮台，查看橘树、果筐、遮阳帆和叶影 | L03、Harvest |
| L04 潮池 | Tidal Pools | 从木栈道看环形跌水、种植岛、检修桥和阀组 | L04、Weir |
| L05 静湾 | Stillwater Bay | 沿池边走到弧形书座，观察花树和阅读灯的倒影 | L05、Library |
| A 玻璃花园 | Glass Garden | 进入悬吊温室下方，回望列车与换乘廊 | A、Conservatory、Train |
| B 窑市 | Kiln Market | 沿陶土排烟罩下的吧台走到陶器墙 | B、FoodCourt、Market |
| 灯庭 | Lantern Court | 在公共桌旁仰望盘旋的灯笼与三层回廊 | Court |
| 总装船坞 | Keel Yard | 先看整船，再走过连桥近看开放的船肋与总装吊具 | Yard、Keel |
| 主轴大厅 | Central Hall | 从同心结构环下经过，可操作中央星图 | Hub |
| Dock 01 | Dock 01 gallery | 在气闸内侧沿扶手灯看接驳船与压力窗 | Dock、Shuttle |

上层陈设、潮池检修桥、邻泊位接驳船及在建船体用于场景展示。可行走区域包括站厅、子午仪书廊二层、池边栈道、换乘廊、观船台与登船廊。列车和电梯沿用原有运行及存档逻辑。

## 重建

- [Tideport.py](../Tools/StationCity/Tideport.py) 用米建模，生成 22 组 FBX、顶点接触阴影和独立简化碰撞体。站牌在建模阶段转为网格。默认字体路径为 `C:/Windows/Fonts/simhei.ttf`，可通过 `TIDEPORT_FONT` 指定支持中文的字体。
- [ImportArt.py](../Tools/StationCity/ImportArt.py) 导入到 `/Game/Survey/OrbitalStation/City/Ginkgo`。生成物随项目保存，日常运行无需 Blender。更新水面着色时附加 `-TideportWater`。
- [TideportHalls.cpp](../Source/StarProject/TideportHalls.cpp) 负责场景装配和局部照明。西窗线站厅使用各站街面坐标，跨区站使用站台坐标，车身跟随列车。固定廊窗独立于旋转窗幕墙。
- [GinkgoStreet.cpp](../Source/StarProject/GinkgoStreet.cpp) 在各自甲板的局部坐标中计算镜头与水面的相对变换。临近且朝向水面时才分配倒影贴图。倒影只绘制指定的水上物件，窗外行星以简化亮度近似。

在仓库根目录用 Blender 5.3 和 UE 5.8.4 重新制作这批资产。已有基础街区材质时可单独更新。

```powershell
$engine = 'E:/UNREAL ENGINE/UE_5.8'
$blender = 'C:/Program Files/Blender Foundation/Blender 5.3/blender.exe'
$parts = 'Arcade Meridian FruitCourt Citrus Magnolia TidalCourt StillCourt TidalBase StillBase TidalSheet StillSheet Spill PlatformWing Orangery Kilns Crossline LightCourt Liner KeelWalk Rotunda Collar Tender'.Split(' ')
$include = ($parts | ForEach-Object { 'Ginkgo' + $_ }) -join ','
& $blender --background --factory-startup --python-exit-code 1 --python Tools/StationCity/Tideport.py -- @parts
if ($LASTEXITCODE) { throw 'Blender export failed' }
& ./BuildEditor.ps1 -EngineRoot $engine
if ($LASTEXITCODE) { throw 'Editor build failed' }
& "$engine/Engine/Binaries/Win64/UnrealEditor-Cmd.exe" "$PWD/StarProject.uproject" "-ExecutePythonScript=$PWD/Tools/StationCity/ImportArt.py" -unattended -nullrhi -nosplash -NoAudio -Ginkgo -FixturesOnly -TideportWater "-BlockSet=$include"
```

导入前关闭使用这些资产的编辑器实例。核对日志中的 `MERIDIAN_BLOCKS_COMPLETE 22` 及 Python 报错。车站的玩家碰撞、线路、上下车和存档由运行时代码处理。

## 复测

在打包的 Development 游戏中运行。路线检查包含读牌和屏幕投影，需要启用渲染。新增的 `-TideportWalk` 会在原路线中加入四座站厅、二层书廊和两座跨区站的行走段。

```powershell
$game = './Build/TideportStations/Final/Windows/StarProject.exe'
foreach ($case in 'GinkgoRide','GinkgoExchange','StationCityWalk','TideportViews') {
    $out = (New-Item -ItemType Directory -Force "Build/TideportStations/Review/$case").FullName
    $extra = @("-UserDir=$out/Profile", "-SurveyTestProfile=Port$case", '-TideportWalk')
    if ($case -eq 'GinkgoRide') { $extra += '-WestCall' }
    & ./Tools/StationLife/Run.ps1 -Game $game -Case $case -OutputDir $out -SimFps 24 -Extra $extra
    if ($LASTEXITCODE) { throw "$case failed" }
}
```

实拍完成后，在根目录运行以下命令生成可离线打开的概念与实拍对照页。页面嵌入原始图片，左右键切换站点，点击图片放大。

```powershell
node Tools/StationCity/CompareStations.cjs Build/TideportStations/Review/TideportViews Build/TideportStations/Tideport.html
```

`GinkgoRide` 从 L01 逐站上楼并从 L05 直达返回。`GinkgoExchange` 从水街出发，换车厢、穿过换乘廊、步入两座跨区站、进窑市后原路返回。`StationCityWalk` 从 Dock 01 穿越气闸，操作星图，经灯庭和窑市到总装船坞再返回。`TideportViews` 使用固定观察点，在 A、B 两站分别安排一列车停靠以便对照。实乘测试不使用这些拍摄位置。
