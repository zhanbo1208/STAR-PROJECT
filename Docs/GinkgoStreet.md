# 银杏水街 · A22 西窗廊

从 **F10 → Orbital station / Ginkgo Street** 到第一座桥。朝街道深处看时，左边是银杏和住宅，右边是观景窗。沿窗走到第二座桥，向左过桥，正对 **201–306** 楼梯厅。上到二层右转，第一户是 **204**。

从 Dock 01 步行前往时，搭乘 Lift 01 时按 **2** 到 A 区，沿 Lantern Court 的 **22 WEST / GINKGO STREET** 指引，走灯庭中央两排树池之间的通道。横穿居住环到另一侧窗廊，向水街入口转弯。离开时沿 **LANTERN COURT / LIFT 01** 返回。

## 银杏中枢与列车出口

用 **F10 → Orbital station / Ginkgo Local 01** 可站到首节车厢内。入口跟随列车。停在 L01 银杏站时正前方是银杏中枢。下车后面对导览图右转，跟随 **EXIT 01** 和金色嵌条，在车头缓冲挡之外过横道。走到木饰面墙时左转，楼梯在左手边。上楼到达 01 号站厅。出门左转，在第二座桥旁进入 **201–306** 楼梯厅。

![银杏水街下层平面](GinkgoLocal.svg)

[西窗线](GinkgoLine.md)沿住宅下方行驶，站台侧共四处出入口。列车不在时在站台空处按 **F** 呼车，上车后按 **1–5** 直达目的站。对准车内座位或中枢两侧的等候席按 **F** 入座，再按 **F** 返回过道。中枢导览图上，亮点是上层站厅，中间金色方块是住宅楼梯，三条短线标示过水桥。下方时钟使用站内时间。

去 B 区窑市，从银杏站横道直行进 **Crossline A / To B** 换乘廊，尽头右转上坡，左手边就是跨区列车上车口。返程在 A 站下车，右转进 **L01 / West Line**，下坡后左转回水街。经灯庭的地面路线也可通行。[乘车与换乘详图](GinkgoLine.md)

## 住户操作

使用鼠标对准物件，靠近后按 **F**。门把手、餐椅、床头灯、床铺和厨房水槽各有独立的交互点。站在门框中间时系统会阻止关门。坐下或休息后再按 **F** 起身。阳台入口在窗座旁，背向窗户可经玄关回到楼层外廊。

## 分层与参考

| 层位 | 布局 |
| --- | --- |
| 三层　+6.90 m | 301–306。由二层回转楼梯到达，穿过平台到外廊入户。 |
| 二层　+3.45 m | 201–206。楼梯厅两侧各三户。每户有玄关、衣柜、卫生间、厨房、床铺、餐桌、窗座和阳台。 |
| 街层　±0.00 m | 沿街依次为车站厅、共享厨房、冬园、中央楼梯厅、阅览室、茶室和诊室。三座桥连接住宅侧和行星窗侧。 |
| 下层　−4.20 m | 01 号站厅下行到达站台。两节车厢、银杏中枢和门前通道位于住宅下方。管线廊在水渠下方，和旅客通道分开。 |

这段水街长 58.8 米，分成七跨，每跨 8.4 米。住宅沿用同一套户型，两种阳台交错布置。公共空间可进入参观。

### 建造留白

| 位置 | 附近基准与中心点，米 | 不放置固定设施的范围 |
| --- | --- | --- |
| 银杏中枢 | 水街局部坐标，X 11.60，Y −9.58 | 4.40 × 5.00 m，净高 2.70 m，饰面与嵌线贴地 |
| A 站分流落脚区 | 玻璃花园车站切平面，以环体轴线为 X 零点，X 102.30，Y 0 | 3.30 × 4.40 m，净高 2.52 m |

中枢正对第一处车门。等候席和花池贴管线侧墙布置，门前另有纵向通道。车头缓冲挡在横道之外。在建造前运行[布局检查](../Tools/StationCity/GinkgoLayout.py)，导出时复查网格顶点和碰撞体，进游戏后用 GinkgoConcourse 检查实际净空、地面、座位、门洞和通行路线。

## 光影与材质

窗侧斜光穿过枝叶、栏杆和窗框，住宅里用暖色灯带补光。两套银杏树冠使用带凹口的扇叶，树皮纹理顺着枝干弯曲。花床、睡舱、布帘和餐具的细节独立于通行碰撞。木纹、石料、树皮和织物共用一张四通道纹理，按模型的米制坐标取样，随距离过滤细纹。

水面在居住环局部坐标下使用镜像相机，按视角、位置变化更新倒影。静止时复用上一帧的场景图，波纹单独随时间变化。倒影只包含水街上方选定的结构、桥、绿植等，远景和外窗空隙用环境色补足，未采集完整行星、玩家和住宅内部。桥下水色与岸边波幅按这段水渠的尺寸计算，修改桥位或渠宽时需同步核对材质。

- [银杏水街概念](../ArtSource/Concepts/Tideport/04-canal.png) · [窗边住宅](../ArtSource/Concepts/Tideport/05-home.png)
- [居住环剖面](../ArtSource/Concepts/Tideport/08-section.png) · [水街与住舱平面](../ArtSource/Concepts/Tideport/09-plan.png)

## 位置与维护

站心沿用主城上方 220 km 的固定锚点。街道、设备、碰撞和光源都使用居住环局部坐标。西窗侧 A22-N0 和 A23-S0 腾出连续空间，其他街坊保留原有门牌。楼梯口同时在模型和承重甲板留洞。下层在这一段内沿用居住环重力。

- [安装基准](../Source/StarProject/GinkgoStreet.h) 与 [建筑、灯光、门牌、交互](../Source/StarProject/GinkgoStreet.cpp)
- [街道与住宅模型](../Tools/StationCity/Ginkgo.py)、[车厢与中枢](../Tools/StationCity/GinkgoTransit.py)、[植被与软装](../Tools/StationCity/GinkgoCraft.py)、[纹理生成](../Tools/StationCity/GinkgoRelief.py) 与 [材质](../Tools/StationCity/GinkgoShader.py)
- [住宅交互检查](../Source/StarProject/Tests/GinkgoAccess.cpp)、[步行路线](../Source/StarProject/Tests/StationLifeWalk.cpp) 与 [实景机位](../Source/StarProject/Tests/HabitatSurvey.cpp)

现成资产可以直接构建。重建时，在仓库根目录检查布局，用装有 NumPy 和 SciPy 的 Python 生成四通道纹理，再用 Blender 导出 29 个 FBX。最后一步在 UE 中写入纹理、静态网格、碰撞、细节层级和两种材质。

```powershell
python Tools/StationCity/GinkgoLayout.py
python Tools/StationCity/GinkgoRelief.py
& 'C:/Program Files/Blender Foundation/Blender 5.3/blender.exe' --background --factory-startup --python-exit-code 1 --python (Resolve-Path 'Tools/StationCity/Ginkgo.py').Path
$project = (Resolve-Path 'StarProject.uproject').Path
$importer = (Resolve-Path 'Tools/StationCity/ImportArt.py').Path
& 'E:/UNREAL ENGINE/UE_5.8/Engine/Binaries/Win64/UnrealEditor-Cmd.exe' $project "-ExecutePythonScript=$importer" -unattended -nullrhi -nosplash -NoAudio -Ginkgo
```

在 Development 游戏中用独立存档复查交互和连续步行。`-FromGarden` 使步行测试从 A 站出发。GinkgoLocalViews 拍摄 19 个车站和地面衔接机位，GinkgoViews 拍摄 20 个水街常规机位，`-GinkgoDetails` 增加 9 个近景。实景测试统一居住环起始相位，正常游戏中的窗外景色会随环体旋转变化。

```powershell
$game = './Build/Waterstreet/WestService/Windows/StarProject.exe'
foreach ($case in @('GinkgoConcourse', 'GinkgoAccess', 'GinkgoWalk', 'GinkgoLocalViews', 'GinkgoViews', 'GinkgoOperations', 'GinkgoRide', 'GinkgoLineViews')) {
    $out = (New-Item -ItemType Directory -Force "Build/Waterstreet/Check/$case").FullName
    & ./Tools/StationLife/Run.ps1 -Game $game -Case $case -OutputDir $out -SimFps 30 -Extra @("-UserDir=$out/Profile", "-SurveyTestProfile=Waterstreet$case", "-FromGarden", "-GinkgoDetails", "-forcelogflush")
    if ($LASTEXITCODE) { throw "$case failed" }
}
```
