# 远星物理第一阶段

## 坐标与环境

游戏保留双精度 UE 世界，位置与线速的接口单位为 cm 和 cm/s。动力学使用 m、s、kg、N、rad。FSurveyBodyFrame 的旋转把本地向量转到父坐标系。对于本地位置 r 和本地速度 v，系统速度为 V + ω × (R r) + R v。逆变换先减平移和切向速度，再逆旋转。Child 可以把列车等子坐标系合入生活盘。

FSurveyEnvironment::At 的输入为轨道系统、世界坐标、模拟秒数和是否需要地势。Body 是稳定 ID，OrbitIndex 是运行时轨道行号，ProfileIndex 是大气配置行号。中心速度来自同一时刻的轨道导数。CarryOrbitFrame 只补一次行星中心的帧间位移，局部飞行速度保持相对于行星平移坐标系。飞船和离舱人物按各自坐标选择行星。各行星的真空引力仍随高度衰减。阈值分开处理。

- 径向基准海拔可以为负。大气和引力用它取样，地面、山脊、车站平台与飞船接触另走地形和碰撞。非 Meridian 目前沿用球面支撑。
- 使用原有 Sample 的气体柱截止。角色跟随该星球光学可见顶，越过可见顶后失重。气压、物理引力、个人支撑在这一高度可以同时有不同的值。
- 统一的速度上限为 1,000 − 710 × clamp(实测局部气压 / Meridian 赤道海平面气压, 0, 1) m/s。稀薄气体接近真空速度，零压为 1,000 m/s。旧的单参数高度函数仅用于 Meridian 标尺和既有校准测试。

## 标定与控制

参数在 Config/DefaultGame.ini 的 [SurveyFlight]。这是游戏手感标定，现有资产没有提供工程质量或推进器试验值。所有轴为船体轴，+X 前、+Y 右、+Z 上。

| 项 | 默认值 | 依据 |
| --- | --- | --- |
| 空重与实载 | 6,000 kg 加实际在船重量 | 750 kg 货舱上限对应 12.5% 的质量增量，等推力时满载加速度下降约 11.1%。未提货与已交货部分不计入 |
| 各轴推力上限 | 2,640,000 N | 440 m/s² 空载轴向余量，覆盖原 420 m/s² 低速修正并预留重力补偿。多轴请求经椭球限幅 |
| 反推系数 | 2 | 沿用反向或对向键制动，速度过零后恢复正常推力 |
| 辅助加速 | 海平面 55 到真空 330 m/s² | 旧空载速率乘空重得到力请求，真空前推为 1.98 MN。载货按实际质量求解 |
| 制动 | 高速 195 到 64 m/s²，低速 420 到 210 m/s² | 42 m/s 附近切换，用分段速度积分计算接近零速的剩余位移 |
| 参考迎风面积与 Cd | 14 m² 和 0.34 | 等效固定面积。风在行星切平面合成，阻力与相对风速反向，数值限制避免一步阻力反向加速 |
| 三轴惯量 | 27,000、163,000、171,000 kg·m² | 以紧凑机身近似。逻辑货箱居中，4 × 2 × 2 m 均匀长方体，附加惯量为实载 × (8,20,20) / 12 |
| 三轴控制力矩 | 190,851.75、17,069,320、17,907,077 N·m | 空载滚转约 405 度/s²。俯仰和偏航保留较高响应，避免末段精调过慢 |

辅助飞行以受限推力跟踪目标速度并抵消外力。离座清空驾驶指令，调用同一求解器。静止着陆时支撑面约束机身。开发包使用 -SurveyFreeFlight 或将 FreeFlight 设为 True 可以关闭稳速、自动制动和悬停。自由模式保留引力、气流阻力与惯性。无合力才匀速。量子航行、停靠和解锁阶段由各自动作接管。反推、Shift、左 Alt 精调、Q/E 和对接键位保留。

每帧以至多 1/120 秒的速度子步计算位移。外力使用当前帧的环境，阻力随子步速度更新，碰撞扫过该帧合成位移。货运在帧尾按实际位移记一次里程。量子、接管、着陆切换和恢复不产生人工冲击。合同原有价格、计时、货损阈值、保险及过期规则保持原样。

## 站内支撑与交接

固定主轴、Dock 01、船舱、升降梯和车厢保留人工支撑。Dock 01 用滑橇接地，主轴两泊位用锁定、接桥及解锁流程。A/B 共用负 X 方向的旋转轴，生活盘半径 1,948 m。角速度由 sqrt(9.81 / 1948) 给出，一圈约 88.54 秒。站立和座位跟随局部坐标。离地时把切向速度加一次，在惯性系直线运动后回投到下一时刻的盘内坐标。车厢保留人工竖向重力和碰撞，离地时还按线路切向加减速修正相对运动。门槛接触可以消除垂向速度，这与纯坐标变换的误差分别验证。运行中的列车仍按原有规则在目的站恢复。

## 复跑与证据

在独立物理工作树运行。每次使用新的输出根目录。完整路线使用普通出生点、真实键鼠与货运终端。受控质量、参考系、存档和直送对照有各自的测试夹具。满载起降测试在内存中复制物品目录，将两件工具各设为 375 kg，再通过独立合同实例提货。实飞与直送使用正式配置中每件 30 kg 的工具。

```powershell
$ue = 'E:\UNREAL ENGINE\UE_5.8'
$out = Join-Path $PWD ('Build\Physics-' + [guid]::NewGuid().ToString('N'))
& .\BuildEditor.ps1 -EngineRoot $ue
if ($LASTEXITCODE) { throw '编辑器构建失败' }
& .\PackageWindows.ps1 -EngineRoot $ue -ArchiveDirectory (Join-Path $out 'Package')
if ($LASTEXITCODE) { throw '打包失败' }
$exe = Join-Path $out 'Package\Windows\StarProject.exe'
python .\Tools\Physics\Run.py $exe "$out\Tests" physics core flight planet stations stable direct restart title map west --fps 30
python .\Tools\Physics\Report.py "$out\Tests\physics"
python .\Tools\Physics\Run.py $exe "$out\Tests" turns --fps 15
python .\Tools\Physics\Run.py $exe "$out\Voyage" journey --fps 0
& .\Tools\StationCity\Validate.ps1 -Game $exe -OutputDir "$out\Station" -Group Functional
& .\Tools\TestCheckpointRestart.ps1 -Game $exe -OutputDir "$out\Checkpoint"
python .\Tools\Physics\Run.py $exe "$out\Timing" measure --fps 0
```

Run.py 分配独立 UserDir 和 SurveyTestProfile。direct 与 restart 共享同一个隔离档。各项的 args.json 记录实际参数，run.log 记录断言，result.json 同时核对进程状态和测试全名。physics 目录的 planets.csv 包含旧驾驶与离座限速的公式回放值，load.csv 与 load.svg 记录质量响应，frames.csv 记录六类交接、解析跳跃和十圈局部坐标误差。循环试验是计算探针，实景连续十圈由 turns 运行 HabitatStability 附加测量，输出 ten-turns.csv。另看 HabitatNearView 和站内行程。direct 和 journey 的 manifest.csv 使用实载重量做相同真空输入的响应测量，bill.csv 记录实际账单。启用 -PhysicsTrace 时，motion.csv 记录每次飞船求解的数据，condition 为第一件工具的当前完好度，balance 是本帧记账前余额。定时对照关闭逐帧记录以免写文件影响结果。

对照时把原始包与候选包分别用 measure --fps 0 跑在同机同画质、不同输出目录，使用 Report.py 的 --timing 参数依次传入两个 measure 目录。real_time_dock 统计全程与各段的呈现帧间隔、GPU 时间和显存。ue_csv 统计引擎 CSV 第 201 至 2,000 帧的主线程与工作线程物理时间及进程物理内存。工作线程时间是多线程累计时间，不可与主线程时间直接相加当作一帧耗时。自定义飞行计算包含在游戏逻辑内，单次耗时另见直送或旅程 motion.csv 的 physics_us。
