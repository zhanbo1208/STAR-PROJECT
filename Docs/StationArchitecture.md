# 子午线站 · 分区设计

站心固定在主城上空 220 km。两个生活区沿旋转轮各占 132°。从负角向正角走，地址从 01 增至 43，端部半街区随相邻街区使用。每个地址分成两排街坊，四条内街和两条窗廊。下表按街区列出四种主要建筑，东西窗廊分别作为沿街配套。每排错开主次建筑和入口，保留贯通横街和纵向通道。

## A · Glass Garden，长期生活与生态保障

| 地址 | 片区 | 内街功能 | 西窗廊 / 东窗廊 |
|---|---|---|---|
| 01–05 | 苗圃 Seedbank | 水培、林下休憩、水处理、实验诊疗 | 栽植 / 阅读 |
| 06–10 | 春泉 Wellspring | 医务、康复运动、静养居所、内庭 | 观星 / 栽植 |
| 11–15 | 书院 Lyceum | 阅读档案、天文教学、居住、咖啡 | 阅读 / 茶座 |
| 16–20 | 阶庭 Terraces | 住宅、社区厨房、花园、健身 | 栽植 / 观星 |
| 21–24 | 灯庭 Lantern | 迎宾花园、居住、阅读、诊疗 | 阅读 / 栽植 |
| 25–29 | 子午仪 Transit | 天文、图书、运动、居住 | 观星 / 茶座 |
| 30–34 | 果庭 Orchard | 食堂、水培、林下休憩、居住 | 茶座 / 栽植 |
| 35–39 | 潮池 Tidal | 循环水、运动、诊疗、水培 | 栽植 / 阅读 |
| 40–43 | 静湾 Stillwater | 居住、花园、阅读、天文 | 阅读 / 观星 |

## B · Kiln Market，港口生活与维修补给

| 地址 | 片区 | 内街功能 | 西窗廊 / 东窗廊 |
|---|---|---|---|
| 01–04 | 转运 Bond | 仓储、装配、水处理、值班食堂 | 茶座 / 观星 |
| 05–09 | 工坊 Forge | 装配、材料检验、仓储、工班宿舍 | 阅读 / 茶座 |
| 10–14 | 勘测 Survey | 天文导航、样品检验、档案、装配 | 观星 / 阅读 |
| 15–19 | 冷链 Coldstore | 水培、生鲜库、厨房、循环水 | 栽植 / 茶座 |
| 20–24 | 窑市 Kiln | 餐饮、样品检验、装配、仓储 | 茶座 / 观星 |
| 25–29 | 船坞 Slipway | 装配、循环水、导航、物流 | 观星 / 阅读 |
| 30–34 | 换班 Relief | 运动、工班宿舍、医务、厨房 | 阅读 / 栽植 |
| 35–39 | 物料 Assay | 样品检验、仓储、档案、医务 | 栽植 / 观星 |
| 40–43 | 归港 Haven | 中庭、厨房、宿舍、运动 | 茶座 / 栽植 |

## 保留的动线

A22–23、B22–24 的东侧两列让给电梯、灯庭、花园、夜市、船坞入口与 Crossline。沿窗 172 个既有门牌的房间用途、设备与存档键保持不变。A22-N0 与 A23-S0 两块西窗廊用地现连成一段[银杏水街](GinkgoStreet.md)，由三座桥、六间街层公共用房、十二套住宅和下层站台组成。内街保留一条中央走廊和两条横街。工间、诊室、书库和餐厅设有隔墙、过门、观察口和各自的顶灯。花园、温室与窗边通道保持开敞。[新站厅](TideportStations.md)采用中英文站名和线路色条。原有操作牌保留英文。

每个街坊的布局由 [MeridianDistricts.h](../Source/StarProject/MeridianDistricts.h) 确定。内街取 1–4 号，窗廊为 0 和 5 号。两排街坊标为 S 和 N，01 和 43 的端部另标为 T。楼板、车站、轨道与车辆沿用共同的旋转坐标。

从 Crossline 站台沿中轴向内，A 站候车厅设有树下环座、书架与阅读桌，B 站设有寄存柜、行李输送台与值班柜台。每厅靠近站台一侧的两排双座可以用 **F** 入座和起身。两侧输送线可以独立发件、暂停和取件。

## B 区操作路线

从 **Crossline B** 下车，沿 **Baggage Exchange** 中央通道往站内走。左右两侧的 **Bag Drop** 都有入口。继续向里，通过行李厅另一端的门，就能到达 3 号内街。面向站内时，左侧为 B23-S3 加工间，右侧为 B22-N3 材料实验室。进入各自的横街后，沿中央走廊寻找标有 F 的设备面板。

面向控制台，在约两米内按 **F**。运行时可在启动面板按 **F** 暂停和继续。完成提示音响起后再按 **F** 取件或读数。离开时机器继续工作，暂停、完工和已领取状态随 F5 存档，F9 读档。控制距离与视线受墙体和设备外壳限制。

| 控制台 | 工序 | 结果 |
|---|---|---|
| B 站行李厅 · Send Bags | 两条独立滚筒线各搬运一对箱子，穿过检测架，用时 5.5 秒 | 沿线走到远端的 Claim Bags 按 F 领取。空带在发送端按 F 装下一批，再按 F 发出。 |
| B22-N3 等 · Mineral Optics | 转台选样，探头下降扫描，6 秒后复位 | 按 F 查看矿物和成分。每次读数后切换下一种样品，依次为玄武岩、铜和石英。 |
| B23-S3 等 · Seal Former | 摆臂对位，喷头沿旋转工件分层成形，8 秒后收臂 | 按 F 取密封件。到窑市 04 号 Seal Repair 的维修台按 F 安装并检漏，每次消耗一件。 |
| B25-S3 等 · Recovery | 旋开阀轮，泵运行后关阀，5 秒后可出水 | 按 F 将 20 升水注入回收罐，显示累计回收量。 |

B 区 48 座加工楼、39 座材料实验楼和 29 座水处理楼各设六个独立工位。行李厅另有两条线，每条有收发两个操作点。运行灯随工序变化，到位后转绿。运动部件、音源与灯光共用转盘的局部坐标和相同的工序进度。离开听声范围时释放音源，回到附近按当前进度恢复。

## 美术源文件与复查

1. 在仓库根目录用 Blender 5.3 后台运行 [Blocks.py](../Tools/StationCity/Blocks.py)。脚本读取檐口高度，按米建模，生成 16 类双版本街坊、灯庭、花园、夜市、两站候车厅和 10 套沿窗房间内装。[Workshops.py](../Tools/StationCity/Workshops.py) 负责房间构件、窑市、行李厅及 14 个可独立安装的设备模型。用 [ProcessSound.py](../Tools/StationCity/ProcessSound.py) 生成四段单声道循环和一段完成音。每个模型含表面编号、按米展开的纹理坐标和顶点遮蔽。可在命令末尾加 `-- Grove Ward` 等名称单独重建。
2. 用 UE 5.8 编辑器运行 [ImportArt.py](../Tools/StationCity/ImportArt.py)。模型和材质导入到 `/Game/Survey/OrbitalStation/City/Blocks`。每个街坊有三级细节和简化碰撞。装饰地面顺着转盘弧度覆盖在承压甲板上，实际接地仍由原甲板提供。传入 `-FixturesOnly -BlockSet=Drive,Water,BaggageHall` 可以沿用已有材质并只重导设备、音效和选定房间。
3. 外壳使用沿圆周连续的金属涂层和单独的细节材质。[结构件](../Source/StarProject/MeridianServiceGeometry.inl) 覆盖轮缘、轴承、辐条、货舱、主轴、长叉与天线，管束按视距收拢。主轴、承重轮缘和轴承采用圆角截面。窗廊玻璃、灯带、泊位标志和轴向连接廊复合板沿用各自的专用材质。
4. 在打包的 Development 游戏中运行 `StarProject.Orbit.StationCitySystems` 核对街坊模型和列车，运行 `StarProject.Orbit.StationArchitecture` 获取外观与室内实景。通过 `-HabitatOutput` 指定输出目录。前者写入 `neighborhoods.csv` 和 `built-plots.csv`，后者保存逐视角图片和帧时间。

完整路线由 `StarProject.Orbit.StationCityWalk` 检查。角色从 Dock 01 步行进站，在灯庭和玻璃花园停留，搭乘 Crossline 去窑市和船坞，乘返程车并回到 Dock 01。

### 设备验证

[StationMachines.cpp](../Source/StarProject/StationMachines.cpp) 负责工位、控制和运动曲线。[StationProcessTests.cpp](../Source/StarProject/Tests/StationProcessTests.cpp) 核对工序、操作视线、碰撞、运动实例和音源。用 [Validate.ps1](../Tools/StationCity/Validate.ps1) 的 Functional 组检查整站路线和跨进程读档。单独录制设备时，可在项目根目录运行以下命令。视频编码使用本机 ffmpeg。

~~~powershell
$game=(Resolve-Path 'Build/Foundry/Release/Windows/StarProject.exe').Path
./Tools/StationCity/Validate.ps1 -Game $game -OutputDir Build/Foundry/Review -Group ProcessFilm
python Tools/StationCity/ProcessFilm.py Build/Foundry/Review/ProcessFilm Build/Foundry/Review/Machines.mp4
~~~

录制程序将角色放到各个机位，通过游戏输入发出操作，镜头在操作面板和设备全景之间切换。步行通路另由 StationWorksWalk 连续检查。

