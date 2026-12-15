# Freight RD · 货运研发工作台

工作台来自 [PR #22](https://github.com/zhanbo1208/STAR-PROJECT/pull/22) 的 `46ac48e`，复用主工程已有的货运市场、经济模型和字体。四个模块共用一套 `star.rd/1` 数据契约及本地服务，另有集成回放。参见[原始比较报告](docs/Handoff_Evaluation.md)和[交换契约](CONTRACT.md)。

本工具使用合成情景和只读导出的数据。设施预约是模拟凭据，预测金额以整数分为底层单位，界面显示 CR。不会改变正式报价、库存、账本、SaveGame 或 Unreal 运行逻辑。

## 运行

在仓库根目录执行下列命令之一，使用 Node.js 22+，无需安装 npm 依赖。界面组件库用 `design` 启动。服务只监听 127.0.0.1，打开终端打印的地址即可预览。

用静态服务器预览整个仓库时，也可以从[货运市场的设计系统](../FreightMarketUI/design-system.html?lang=zh)进入[界面组件库](design/index.html?lang=zh)。两页共享配色与字体，并沿用所选语言。此入口无需启动模拟服务。

路线、集成回放与全套验证还需要 C++17 编译器。在 Visual Studio 2022 Developer PowerShell 中默认使用 MSVC，其他环境默认使用 g++。也可用环境变量 `CXX` 指定编译器的可执行文件。

~~~sh
node Tools/FreightRD/start.mjs demo
node Tools/FreightRD/start.mjs route
node Tools/FreightRD/start.mjs facility
node Tools/FreightRD/start.mjs economy
node Tools/FreightRD/start.mjs design
node Tools/FreightRD/verify.mjs
~~~

可在模块名后指定端口。默认是 demo，端口由系统分配。验证从任何工作目录启动，默认不覆盖已存的示例和基准。手动再生成对照数据时，从本工具目录运行对应的 `tests/route.mjs --write` 或 `tests/demo.mjs --write`。浏览器测试脚本使用 Python Playwright，支持 STAR_RD_MODULE 环境变量选择页面。JSON Schema 检查可从本目录运行 `python tests/validate.py`，需要 jsonschema。

## 结构与兼容性

- `base/` 存放共有校验、输入输出 schema、Aster 基线示例和 ExportNetwork v1 导入器。用 `node Tools/FreightRD/base/import.mjs network.json` 输出研究情景。
- `route/` 在既有 ActiveJobPlanning.h 之上增加有界滚动、局部搜索、ALNS 等对照，所有可行性判断仍由同一个原生头文件完成。
- `facility/` 模拟服务可用性、预约和取消，输出收发货凭据，不创建真实交接。
- `economy/` 委托既有 EconomyLab / MarketRuntimeLab 计算，通过研究情景做策略和压力对照，复用主仓库配置及经济 C++ 头文件。
- `design/` 为同一组交互视图和 EN/ZH 设计样例，字体沿用 FreightMarketUI 下的 OFL 文件。
- `demo/` 把需求、路线、预约和预计结算串联。随包合成样本为 4 单、8 站、1,620 秒和 844.85 CR。尚未覆盖已上船/归还的集成回放和真实 UE 场景。

浏览器测试截图保存在仓库的 `Saved/FreightRD/` 目录。
