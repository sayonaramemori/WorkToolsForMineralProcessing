# 代码重构与改进记录

新版实施遵循 [独立版抽象手册](docs/RefactorArchitecture.md)。原版 src 保留为行为对照，勾选前须注明通过验收的版本。

## TodoList

勾选表示已满足对应验收条件。修复后在条目末尾补充提交号和验证结果。待业务确认的项目保持未勾选。

### 第一阶段 · 建立回归基线，收敛编辑状态

- [x] [01 隔离固定测试数据与日常样例](#task-01)
- [x] [02 合并批量编辑产生的拓扑通知](#task-02)
- [x] [03 统一保存状态与撤销状态](#task-03)
- [x] [04 下沉共享标注类型，消除模块循环依赖](#task-04)
- [x] [05 自动检查模块依赖方向](#task-05)

### 第二阶段 · 降低新增功能的修改范围

- [x] [06 统一设备定义、默认参数与持久化标识](#task-06)
- [x] [07 统一结果指标定义与显示设置](#task-07)
- [x] [08 提取项目控制器和项目会话](#task-08)
- [x] [09 提取画布编辑及其他用例控制器](#task-09)
- [x] [10 按业务职责整理服务目录](#task-10)

### 第三阶段 · 现有功能分层与独立交付

- [x] [12 分离可编辑流程、画布布局与项目恢复](#task-12)
- [x] [完整项目编解码脱离画布](#task-12)
- [x] [历史栈通过接口回放](#task-08)
- [x] [方案管理和导出规则脱离主窗口](#task-09)
- [x] [独立目录构建与验证](docs/RefactorArchitecture.md#固定回归数据与样例启动)　`39c3eab` 通过 23 层检查和 27 组测试

### 第四阶段 · 设备扩展与增量撤销

- [x] [11 支持可配置端口及多出口约束](#task-11)　`61b1e15` 单入料、2 至 8 个出口
- [x] [13 为高频局部操作引入增量撤销](#task-13)　`af3d2b8` 改名、移动、尺寸和测量

## 基线与回退

- 重构分支 `refactor/architecture` 基于 `main` 的 `d506121`。该提交已保存审查时的全部 62 个文件变化（59 个修改、3 个新增），可作为重构前的回退点。
- 后续改造在重构分支进行，每个可独立验证的改动单独提交。
- 回退已提交的改造时，先保护未提交的工作，再按依赖逆序用 `git revert <提交号>` 撤销相应提交。不要用硬重置覆盖本地修改。
- 新版改动先运行相关测试，再执行 `python3 src_refactor/validate.py`，记录失败项及相对基线的变化。原版对照使用 `python3 scripts/validate.py`。涉及项目格式时加测旧版本读取、保存后重开和撤销恢复。
- 保留现有计算层的独立性、表格会话契约及拓扑变化与几何变化的区分。既有项目的设备键和物流 ID 需要保持兼容。

初次验证时构建成功，17 个测试目标中 15 个通过，v23 和 v24 启动检查通过。两项失败见 01。初次审查根据调用路径识别性能风险。新版已补充[撤销耗时与内存基准](docs/UndoBenchmark.md)。

## 问题、优化方向与验收

<a id="task-01"></a>
### 01 固定测试数据

**现状**　[跨线桥检查](tests/cpp/CrossingBridgeChecks.cpp#L155)依赖具有五条回流支路的球磨机，[项目读取检查](tests/cpp/ProjectIoExampleChecks.cpp#L23)要求唯一外部入料为 `12:feed`。两者共用可编辑的 `tests/test.json`。基线样例不满足预期，在临时目录改用 `91d8775` 中的样例后两个测试都通过。

**方向**　将对应场景固定在 `tests/fixtures/`，区分固定断言和示例启动检查。保留当前工作区样例和原有断言。

**验收**　修改日常样例不会影响 `ball_mill_interaction_test` 和 `project_io_test`，两项均通过，跨线桥数量和外部入料语义仍有覆盖。

**新版验收**　`46372d1`。将[三份固定项目](src_refactor/tests/fixtures)纳入独立版，迁入原有 17 组测试并保留断言。Linux、Qt 6.11.1 下仅复制 src_refactor，从空构建目录通过全部 24 个测试及启动检查。将球磨机和项目读写两个测试程序单独复制到空目录，在日常样例不存在和内容无效两种情况下分别运行，四次全部通过。原版测试与日常样例未改动，运行方式见[固定回归数据与样例启动](docs/RefactorArchitecture.md#固定回归数据与样例启动)。

<a id="task-02"></a>
### 02 批量编辑通知

**现状**　[流程组粘贴](src/services/FlowGroupSnapshotPaste.cpp#L37)逐条调用[场景连接操作](src/editor/FlowsheetSceneConnections.cpp)，结束时再次通知拓扑变化。[主窗口刷新](src/app/MainWindowResults.cpp#L17)会使全部方案计算失效并重建快照，观察者还可能读到中间状态。

**方向**　引入可嵌套的场景编辑作用域，累计拓扑和几何变更，在最外层结束时统一通知。明确提前退出、部分失败和撤销记录的处理方式。

**验收**　用 QSignalSpy 验证多连接粘贴和模板插入各只发一次拓扑通知，一次撤销可还原整次操作。纯移动保持计算结果，空操作不发拓扑通知。

**新版验收**　`3ed8218`。[连接命令测试](src_refactor/tests/ConnectionCommandsTest.cpp) 使用 QSignalSpy 验证多连接粘贴、模板插入、多选删除各发布一次拓扑通知。粘贴和模板插入均可一次撤销，空作用域不通知，纯移动不使计算失效。批量通知不提供整批失败回滚。

<a id="task-03"></a>
### 03 保存与撤销状态

**现状**　[主窗口恢复回调](src/app/MainWindow.cpp#L115)直接标记项目已修改。[撤销管理器](src/services/ProjectUndoManager.cpp)另有清洁状态和 200 ms 延迟提交，撤销回保存点后两处状态可能不一致。

**方向**　由统一入口综合保存点、待提交编辑和未命名项目状态，驱动标题与关闭提示。保存或关闭前处理待提交编辑。

**验收**　覆盖保存、修改、撤销到保存点、重做、编辑后立即关闭及保存失败。窗口星号与关闭提示一致，未保存数据不会被静默丢弃。

**新版验收**　`f91d912` 通过[会话和窗口测试](src_refactor/tests/ProjectSessionTest.cpp)。标题、撤销菜单和关闭确认共用待提交状态与保存点。覆盖编辑后立即撤销、合并期间改回原值、保存失败、撤销回保存点、重做、立即关闭及取消关闭。

<a id="task-04"></a>
### 04 共享标注类型

**现状**　[文档](src/document/FlowsheetDocument.h)、[图元](src/graphics/items/ProductLineItem.h)引用 [AnnotationTypes.h](src/annotations/AnnotationTypes.h)，标注管理又依赖文档、编辑器和图元，形成目录级双向依赖。

**方向**　将共享记录、样式与指标值类型移入低层模块。标注绘制、交互及图元管理留在 annotations。

**验收**　document 和 graphics 不再引用 annotations 实现目录，core 不依赖图元或窗口。标注编辑、方案切换及项目往返测试通过。

**新版验收**　`f2918f6`、`cb2d0cb`。共享标注值移到 core，QtCore 计算测试及标注、方案、存档回归通过。

<a id="task-05"></a>
### 05 依赖检查

**现状**　[模块边界](docs/MODULE_BOUNDARIES.md)主要靠人工维护，应用目标递归编译源码，越层引用未必触发构建错误。

**方向**　按允许依赖检查项目内部 include，纳入[验证脚本](scripts/validate.py)。优先保护 core、topology 和 UI 会话边界。

**验收**　正常代码通过，临时加入反向依赖时检查失败并报告文件及引用路径。删除测试用违规引用后验证恢复通过。

**新版验收**　`f2918f6`、`cb2d0cb`。18 层共 210 个源码文件通过直接依赖检查。临时反向引用、私有头引用和原版路径均按预期被拒绝。

<a id="task-06"></a>
### 06 设备定义

**现状**　[设备枚举及能力判断](src/core/FlotationUnit.h)、[创建设备](src/app/MainWindowCanvas.cpp)、[设备名称](src/app/MainWindowPresentation.cpp)、[拓扑映射](src/adapters/CanvasTopologyBuilder.cpp)和[存储键](src/services/ProjectUnitKindCodec.cpp)分散维护。遗漏注册可能写出空键。

**方向**　以 UnitDescriptor 和 UnitRegistry 集中管理稳定键、名称、默认尺寸、端口能力及平衡模型。菜单与创建入口读取定义，绘制和特殊几何仍由 graphics 实现。特殊参数由对应读写逻辑校验。

**验收**　遍历所有设备验证定义完整、键非空唯一、编解码可逆。旧类型可读，球磨机、浓密池、三产品和分流设备的默认值、端口及计算保持兼容。

**新版验收**　`f2918f6`、`cb2d0cb`。22 种内置设备已统一登记并逐项检查存储键和出口数。自定义三产品筛通过菜单、往返存档和物料平衡验证。四产品等新拓扑见 11。

<a id="task-07"></a>
### 07 结果指标

**现状**　[标注类型](src/annotations/AnnotationTypes.h)中的持久化设置与运行时设置重复保存可见性。[菜单](src/ui/ResultMetricMenu.cpp)、[显示同步](src/annotations/AnnotationManagerDisplay.cpp)、格式化及 JSON 读写分别处理各指标。

**方向**　集中定义指标键、标签、符号、单位及默认精度，统一可见性配置。保留计算层对公式的所有权，并区分项目设置与本机偏好。

**验收**　逐项切换指标后菜单、画布与重开项目的显示一致。旧项目缺少字段时使用兼容默认值，多组分显示正确。

**新版验收**　`a7fa4ca`。菜单、结果卡和项目读写共用[指标定义](src_refactor/core/include/annotations/ResultMetrics.h)，删除标注管理器内的显示设置副本。[指标集成测试](src_refactor/tests/ResultMetricsTest.cpp)逐项验证菜单切换、保存重开、铜锌双组分、缺失回收率、中文与符号、自定义单位和 v23 缺省值。非法开关类型导入失败且当前项目保持不变。原有 17 组临时兼容测试全部通过。

<a id="task-08"></a>
### 08 项目控制器与会话

**现状**　[MainWindow](src/app/MainWindow.cpp)同时管理文档、场景、控制器和撤销栈，并依赖手工析构顺序。加载标志还决定拓扑刷新时是否保留已恢复的计算结果。

**方向**　由 ProjectSession 明确项目对象所有权和销毁顺序，ProjectController 协调新建、打开、保存、撤销恢复及修改状态。窗口负责对话框和界面装配。

**验收**　连续打开、导入失败、撤销恢复及关闭窗口均有测试。加载失败保留当前项目，恢复后已计算方案不被误清空，旧会话无残留回调。

**新版验收**　`f91d912` 提取 [ProjectSession](src_refactor/session/include/app/ProjectSession.h) 和 [ProjectController](src_refactor/session/include/app/ProjectController.h)。双会话隔离、连续打开、导入失败后继续撤销、恢复已计算方案和带延时任务销毁窗口均通过测试。Linux 下通过 21 层直接引用检查、独立验证及 17 组临时兼容测试。验证条件见[抽象手册](docs/RefactorArchitecture.md#项目会话与保存协议)。

**历史层解耦**　`45c5fc5` 用 [HistoryTarget](src_refactor/history/include/history/HistoryTarget.h) 替换具体场景、编辑器与文档依赖。[内存目标测试](src_refactor/tests/HistoryTargetTest.cpp) 在无 QtWidgets 的进程内验证局部回放、快照恢复、保存点及撤销后分叉。全部 26 组验证通过。

<a id="task-09"></a>
### 09 画布与其他用例控制器

**现状**　MainWindow 虽拆成多个实现文件，设备创建、选择同步、剪贴板、方案和导出仍共享窗口私有状态。

**方向**　先提取 CanvasController，再按实际依赖拆分剪贴板、方案或导出用例。参考 [TerminalTableSession](src/contracts/TerminalTableSession.h) 提供窄接口，避免控制器持有整个窗口。

**验收**　设备创建和编辑可脱离主窗口测试。画布与表格双向选择无递归刷新，快捷键、复制粘贴及撤销行为保持一致。

**新版验收**　`3ed8218`、`c5ed8db`。画布编辑与选择同步由 [CanvasController](src_refactor/session/include/app/CanvasController.h) 处理，剪贴板和模板插入由 [CanvasClipboard](src_refactor/session/include/app/CanvasClipboard.h) 处理。[独立测试](src_refactor/tests/CanvasControllerTest.cpp)覆盖设备创建和属性编辑、双向选择防递归、失败删除、批量分配 ID、粘贴和撤销。17 组临时兼容测试全部通过，包含画布快捷键、表格筛选、药剂和模板交互。

**方案与导出**　`39c3eab` 将方案管理、对比数据准备交给 [ScenarioController](src_refactor/controllers/include/app/ScenarioController.h)。窗口从项目控制器取得流程快照，导出模块统一处理格式选择、画布背景恢复和 Excel 物流顺序。新增[方案测试](src_refactor/tests/ScenarioControllerTest.cpp)，补充导出失败和恢复流程顺序检查。工作区 27 组测试及四份项目启动验证均通过。

<a id="task-10"></a>
### 10 服务目录

**现状**　[services](src/services) 混合计算、持久化、导出、历史记录、模板、剪贴板和偏好设置，依赖范围难以辨认。

**方向**　随业务修改逐步按职责分目录，同步更新 include、[新版 xmake 测试源集](src_refactor/xmake.lua)及模块文档。纯移动与行为修改分开提交。

**验收**　应用和独立测试目标均可从干净构建目录编译，依赖规则和文档路径有效。

**新版验收**　`8a980ac` 将 44 个文件迁入八个[业务目录](docs/RefactorArchitecture.md#服务目录与依赖)，更新 76 处头文件引用。模板存储拥有独立构建目标，clipboard 移除对 persistence 和 contracts 的直接依赖。Linux 下关闭编译缓存，从空构建目录编译应用与七个独立测试，全部通过。22 层依赖检查、四份项目启动验证、17 组临时兼容测试及手册链接检查均通过。

<a id="task-11"></a>
### 11 可配置端口

**现状**　[拓扑类型](src/topology/TopologyTypes.h)使用左右产品、可选中间产品和左支路百分比表达分选设备。多层筛、独立补水口和多出口比例约束会牵动计算、布局与存储。

**方向**　出现三出口以上或多独立入口需求时，引入稳定端口 ID、方向、业务角色及约束集合。锚点与方向布局由图形层管理，保留旧物流后缀。

**验收**　新增多出口样例验证连接、守恒、比例校验、复制及存档。旧项目的测量、药剂和标注仍指向原物流。

**新版验收**　`61b1e15`。[四出口样例](src_refactor/examples/four-way-split.json)覆盖定比分流，并在测试中切换为无固定比例的分选模型。验证连接、出口锚点、干量与组分守恒、比例校验、整组复制和无外部配置重开。重复 ID 和损坏的出口记录被拒绝，原项目保持不变。旧物流的测量、药剂和结果标注回归通过。详见[接口与调用规则](docs/RefactorArchitecture.md#配置式出口的接口和调用规则)。本轮支持单入料，独立多入料未纳入范围。

<a id="task-12"></a>
### 12 独立流程模型与项目恢复

**现状**　连接关系由图元持有，[项目反序列化](src/services/ProjectSerializer.cpp#L65)先构造验证场景，再重建实际场景。无界面校验和批量编辑依赖图形对象。

**方向**　需要无界面处理或自动生成流程时，先提取纯数据连接校验，再分离可编辑流程、布局和方案数据。保留计算快照边界，迁移期间明确唯一写入入口。

**验收**　可在不创建图形场景的条件下读取并校验连接。相同项目的计算快照与原流程一致，非法连接不会破坏当前项目，画布重建保留手动路线。

**新版验收**　`7ff8414`。[ProcessGraph](src_refactor/process/include/process/ProcessGraph.h) 与 [ProcessJson](src_refactor/flowio/include/flowio/ProcessJson.h) 可在 QtCore 下读取和校验连接。四份样例与原版快照一致，非法引用不会覆盖当前项目，手动路线及尺寸往返检查通过。后续的连接命令迁移记录见 09。

**项目编解码**　`c58f089` 增加独立 [projectio](src_refactor/projectio/include/projectio/ProjectCodec.h) 层。完整项目编解码测试只链接 QtCore，覆盖 v23 升级、v24 往返、计算标记、颜色及解析失败后输出不变。桌面恢复保留临时场景和已计算方案重算。全部 25 组验证通过。

<a id="task-13"></a>
### 13 高频操作的撤销成本

**现状**　[ProjectUndoManager](src/services/ProjectUndoManager.cpp)保存完整 JSON 快照，恢复时重建场景并重算已计算方案。高频局部编辑的成本随项目规模增长。

**方向**　先测量不同设备数与方案数下的耗时和内存。若开销明显，为移动、尺寸、测量和改名引入局部命令，复杂拓扑操作保留快照。命令使用稳定 ID，避免场景重建后引用失效。

**验收**　记录同一数据集改造前后的耗时与内存。混合局部命令和完整快照连续撤销、重做后，数据、布局、计算状态及保存点一致。

**阶段进展**　`f42678d` 完成[13 组改造前基准](docs/UndoBenchmark.md)。500 台设备、5 个未计算方案的撤销和预览合计中位数约 297 ms。

**改名试点**　`b8a1ec3` 按稳定 ID 回放改名，保留各方案计算结果与预览，更新物流表格和计算问题面板。混入其他改动时使用快照。通过 24 组测试、启动检查及[改造后复测](docs/UndoBenchmark.md#设备改名增量撤销复测)。该阶段只覆盖改名。

**移动试点**　`09b23d5` 以设备、汇流点和来源物流的稳定 ID 恢复布局。通过 22 层依赖检查、24 组测试和启动检查。[移动复测](docs/UndoBenchmark.md#设备移动增量撤销复测)覆盖合成流程与五路回流项目。500 台设备、5 个未计算方案的移动撤销含预览由约 297 ms 降至 27 ms。正向拖动和完整快照核对仍有优化空间。

**新版验收**　`af3d2b8`。尺寸命令同时恢复下游位置和线长，测量命令按方案与物流 ID 恢复行和计算状态。与完整快照交错回放时核对布局、测量、计算状态和保存点。[六组对照](docs/UndoBenchmark.md#尺寸与测量增量撤销复测)中，200 台设备、5 个未计算方案混合编辑的撤销合计中位数从 34.58 ms 降至 10.96 ms，提交从 5.99 ms 增至 7.26 ms。完整快照仍用于提交核对和复杂编辑。

**最终验证**　两个提交均通过 Linux、Qt 6.11.1 下的 23 层依赖检查、27 组测试、空白启动与四份项目启动检查。重构分支中，`61a8d48` 是本轮两项改动前的版本，`af3d2b8` 是增加配置式端口前的版本。
