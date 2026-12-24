# 独立版抽象手册

## 调用规则

一个一级业务目录对应一个编译层。层内的 private/ 和 include/ 分别放实现和公开契约，二级子目录按职责组织。实现只能直接访问本层实现。跨层只能通过依赖表列出的公开头、值对象、命令和注入的接口协作。禁止相对路径穿透、包含 cpp、依赖原版 src 或从底层反查窗口。Qt 与标准库属于外部依赖。

同层调用约束的对象是私有实现。跨层公开 API 仍有编译依赖。需要替换的行为由调用方声明端口，装配层注入实现。纯值、确定性算法及已有 Qt 控件可直接使用其公开 API。不要为每个值类型创建虚基类。

## 功能分层

| 层 | 唯一职责与入口 | 禁止事项 |
|---|---|---|
| core | 设备、化学式、标注值和结果指标定义 | 不保存场景指针 |
| topology | TopologyGraph、校验和 OpenCircuitCalculator | 不读文档或 Widgets |
| model | 方案、测量、物流描述和快照值 | 不持有可编辑文档 |
| contracts | 表格会话、方案对比和面板显示值 | 不构造控制器 |
| document | FlowsheetDocument 管理方案、测量、共享设置和计算结果 | 不操作图元 |
| graphics | 图元、几何、符号和画布宿主端口 | 不引用具体编辑器 |
| editor | FlowsheetScene 将交互转成命令，更新图元、移动、选择及布线 | 不决定业务连接规则或调用求解器 |
| process | ProcessCommandDispatcher 编辑连接，ProcessGraph 校验连接并生成计算快照，ProcessLayout 保存几何 | 不持有图元或文档 |
| flowio | ProcessJson 读写项目中的流程与布局 | 不调用场景、计算服务或 UI |
| adapters | CanvasTopologyBuilder 提取流程设计或定位索引 | 不写入测量，不重复实现连接规则 |
| annotations | 标注锚点、格式和交互 | 不改拓扑 |
| calculation | 输入装配、多组分计算、诊断 | 不读取场景 |
| projectio | ProjectCodec 读写完整项目值、迁移旧版本并校验内容 | 不依赖活动文档、场景或 QtGui |
| persistence | 文件存取、从画布和文档提取项目、恢复图元及已计算方案 | 不解释项目 JSON 字段，不弹窗 |
| history | 撤销、重做、保存点 | 不定义项目格式 |
| clipboard | 流程组的值快照、复制粘贴与药剂剪贴板 | 不读写模板库或项目文件 |
| templates | FlowTemplateStore 管理模板文件，复用流程组快照和项目编解码 | 不持有活动窗口和项目会话 |
| export | 图像、SVG、Excel | 不改变项目 |
| preferences | 主题、最近项目 | 不写项目格式 |
| ui | 控件、表格、对话框、预览 | 不读取活动文档或访问项目服务 |
| controllers | 处理表格命令、方案和计算预览 | 不依赖窗口或停靠面板 |
| session | ProjectSession 管理项目对象，ProjectController 协调存取与恢复，CanvasController 和 CanvasClipboard 处理画布用例 | 不持有窗口、不弹窗、不写用户偏好 |
| app | 唯一的窗口装配和应用入口 | 不实现求解公式 |

## 服务目录与依赖

新版服务的头文件路径以所属模块开头。调用方在 [xmake.lua](../src_refactor/xmake.lua) 的 layers 表声明直接依赖，通过 `#include "模块名/头文件.h"` 使用公开接口。原版 `services/` 前缀只适用于原版源码。跨模块迁移时同步检查 Qt 元对象编译所需的头文件、独立测试目标和公开契约中的引用。

| 业务 | 公开入口 | 维护边界 |
|---|---|---|
| 计算 | [calculation/FlowsheetCalculationService.h](../src_refactor/calculation/include/calculation/FlowsheetCalculationService.h)、[calculation/CalculationDiagnostics.h](../src_refactor/calculation/include/calculation/CalculationDiagnostics.h) | 输入装配留在 calculation/private，只有计算白盒测试显式加入该路径 |
| 流程文件 | [flowio/ProjectFormat.h](../src_refactor/flowio/include/flowio/ProjectFormat.h)、[flowio/ProcessJson.h](../src_refactor/flowio/include/flowio/ProcessJson.h) | 在 QtCore 下读取格式版本、流程与布局 |
| 项目编解码 | [projectio/ProjectCodec.h](../src_refactor/projectio/include/projectio/ProjectCodec.h) | 无界面读写完整的 v24 项目并支持 v23 导入 |
| 桌面项目存取 | [persistence/ProjectSerializer.h](../src_refactor/persistence/include/persistence/ProjectSerializer.h) | 桥接项目值、画布和文档，负责文件读写 |
| 撤销历史 | [history/ProjectUndoManager.h](../src_refactor/history/include/history/ProjectUndoManager.h) | 通过 [HistoryTarget](../src_refactor/history/include/history/HistoryTarget.h) 读写状态及回放局部命令 |
| 剪贴板 | [clipboard/FlowGroupClipboard.h](../src_refactor/clipboard/include/clipboard/FlowGroupClipboard.h)、[clipboard/ReagentClipboard.h](../src_refactor/clipboard/include/clipboard/ReagentClipboard.h) | 通过 [FlowGroupSnapshotOperations](../src_refactor/clipboard/include/clipboard/FlowGroupSnapshotOperations.h) 捕获或粘贴值快照 |
| 模板库 | [templates/FlowTemplateStore.h](../src_refactor/templates/include/templates/FlowTemplateStore.h) | 依赖 clipboard 的快照接口和 persistence 的项目编码。普通复制粘贴无需加载模板库 |
| 导出 | [export/ExcelDataExporter.h](../src_refactor/export/include/export/ExcelDataExporter.h)、[export/RasterExporter.h](../src_refactor/export/include/export/RasterExporter.h)、[export/SvgExporter.h](../src_refactor/export/include/export/SvgExporter.h) | 工作表构造与工作簿写入保留在 export/private |
| 本机偏好 | [preferences/ThemeService.h](../src_refactor/preferences/include/preferences/ThemeService.h)、[preferences/RecentProjectService.h](../src_refactor/preferences/include/preferences/RecentProjectService.h) | 管理主题与最近项目，不依赖项目序列化 |

[依赖检查](../src_refactor/check_layers.py)拒绝在模块的 include 或 private 下恢复 services 目录，并检查旧前缀、显式列出的构建文件和测试中的项目头文件是否存在。测试目标实际能访问的头文件范围由各自的构建配置验证。修改模板文件格式时运行 connection_commands_test，修改剪贴板行为时同时运行 canvas_controller_test。

`8a980ac` 在 Linux x86_64、Qt 6.11.1 下用仅含新版源码的副本执行 `xmake f -P . -m debug --ccache=n` 和 `python3 validate.py`，另传入仓库三份项目与历史五路回流样例。应用、七个独立测试和启动检查全部通过。工作区增量构建也通过。原有 17 组兼容测试沿用首轮验证条件，额外在临时测试目录提供从旧 `services/` 头文件路径到上表新路径的转发头，全部通过。新版构建不提供这些转发头，外部调用方需要更新 include。

## 已确定的技术决策

保留 C++20、Qt 6 和 xmake。六边形架构的边界放在业务行为与外围实现之间。核心可执行无界面测试，允许 QString、QVector、QHash、QUuid 和 QPointF。实体、命令、测量、快照及计算结果采用可复制的值类型，组合设备能力。只有需要生命周期或通知的会话和控制器使用 QObject。优先使用 std::optional、std::variant、明确所有权的智能指针。

| 编译权限 | 层 |
|---|---|
| QtCore | core、model、process、flowio、projectio、topology、contracts、document、calculation、controllers |
| QtGui | history 的 QUndoStack、颜色转换、符号绘制、路径等表现细节 |
| QtWidgets | ui、graphics、editor、annotations、session、templates、app 及依赖场景的适配器 |
| QtSvg | 导出实现和最终链接 |

### 项目值、桌面恢复与历史回放

- `ProjectCodec::decode(bytes, data, &error)` 在临时值中校验完整项目。失败时，调用方已有的 [ProjectData](../src_refactor/projectio/include/projectio/ProjectData.h) 和可选计算快照保持不变。读取上限为 64 MiB。v23 的共享文字迁移到各方案，`encode(data)` 统一生成 v24。
- `calculatedScenarioIds` 是存档中的已计算标记。编解码层不运行求解器，也不保存数值结果。直接编辑项目值时应同步维护标记。桌面端从各方案的结果提取标记，在恢复时复用校验得到的计算快照，按标记重算并恢复当前方案。
- 颜色写成 `#aarrggbb`，空串表示继承主题，透明黑保留为有效颜色。QtCore 读取支持六位和八位十六进制。桌面适配器注入旧颜色名解析函数，保持旧项目兼容。
- 历史层只依赖 process 中的值对象和 Qt 撤销栈。项目控制器先构造 [SceneHistoryTarget](../src_refactor/session/include/app/SceneHistoryTarget.h)，再注入 `ProjectUndoManager`，并把场景移动信号接到 `noteMovement()`。适配器负责捕获、完整恢复、局部回放及差异识别。历史栈不解释字节格式，也不持有图元或文档引用。替换目标时要保证其寿命覆盖历史栈。
- [编解码测试](../src_refactor/tests/ProjectCodecTest.cpp)与[内存历史测试](../src_refactor/tests/HistoryTargetTest.cpp)分别验证纯数据往返和脱离画布的混合回放。包含图元的 clipboard、editor 与 persistence 仍属于桌面适配器。

## 接口和调用顺序

1. 读写分离。表格调用 TerminalTableSession::snapshot() 读取只读状态，通过 submit(TableCommand) 提交写请求。快照引用只在下一次变更前有效。方案对比使用值快照，属性、问题和模板列表仅接收显示值。
2. 命令入口校验稳定 ID、约束和参数。失败返回错误，不发布成功事件。一次批量编辑合并为一个撤销单元。画布现有直接编辑路径逐步迁移，禁止新增 UI 直写文档的捷径。
3. 项目会话内使用类型化 Qt 信号。拓扑变更使各方案结果失效，测量变更仅影响当前方案，几何和选择变化不重算。订阅者依据 ID 重新读取状态，禁止全局事件单例和在刷新中重发原命令。
4. 计算接收拓扑快照及测量，生成结果值。预览不写入项目，正式计算由应用层提交。持久化、导出和选择定位均不得成为计算入口的依赖。
5. 按稳定 ID 关联设备、布局和图形。ProcessUnit 管理类型和端口，UnitLayout 管理坐标与尺寸，ProcessLayout 管理设备布局和手动路线，图元负责显示和交互。目前 FlotationUnit 是兼容载体，既有位置字段随存档保留。禁止在设备定义中存储图元指针。
6. 画布图元只经 CanvasGeometryHost、CanvasConnectionHost 请求宿主操作。装配层先建文档和场景，后建控制器及视图，退出按相反顺序断开订阅。不要缓存可能在撤销恢复时销毁的图元。

## 项目会话与保存协议

每个窗口拥有一个 [ProjectSession](../src_refactor/session/include/app/ProjectSession.h)。会话按声明顺序构造文档、场景、标注管理器、表格控制器、计算控制器和 [ProjectController](../src_refactor/session/include/app/ProjectController.h)。项目控制器持有撤销管理器。最后构造画布控制器和画布剪贴板，借用前述对象。窗口先释放借用这些对象的面板并解绑视图，会话再停止延时提交、移除标注、清空场景。会话也可在 QApplication 下独立运行。

- 装配完显示信号后调用 create(center) 或 open(path, error)。同一窗口切换项目时复用会话内的对象，成功后重建历史基线。禁止跨项目保留图元地址。不同会话分别维护路径、场景、计算状态和历史。
- 打开文件前由窗口确认是否保存。解析、流程校验和临时场景构建完成后，场景发出 designAboutToBeReplaced，标注管理器才可释放旧图元。失败时保留原路径、文档、场景和历史。最近项目和视口只在成功后更新。
- 普通拓扑编辑使已有计算失效。加载和历史恢复期间保留按存档重算的方案。控制器更新表格和计算快照后发出 streamsChanged，界面再刷新名称和选择。只修改设备名称时会话内部刷新标签，无需发出拓扑变更。
- 标题订阅 stateChanged 并读取 isDirty()。未命名、有待提交编辑或撤销栈偏离保存点，任一条件成立即显示星号。延时合并期间可立即撤销。合并后快照相同则不增加历史记录。关闭、新建和切换前调用 needsSavePrompt()，先提交待处理编辑，再判断是否提示。只有明确放弃或成功保存才可继续。
- save(path, error) 写入成功后更新路径和保存点。撤销、重做调用 history() 返回的管理器，不直接驱动底层 QUndoStack。设备改名、移动、尺寸与测量优先使用局部命令，其余编辑沿用完整快照。详见[增量撤销协议](#增量撤销协议)。

`f91d912` 在 Linux 和 Qt 6.11.1 下通过 21 层直接引用检查、[会话与窗口测试](../src_refactor/tests/ProjectSessionTest.cpp)及其余独立测试。启动检查覆盖空白窗口、仓库中三份 JSON 和历史五路回流样例。按首轮验证记录的临时构建方式重新编译并运行原有 17 组测试，全部通过。

## 设备扩展协议

采用注册表、组合、策略和受限 JSON 配置。内置设备有不可变的稳定键。新增同类设备复用既有端口组合、绘制及平衡策略，用独立 ID 保存配置身份。配置只能声明数据，不能执行代码。未知策略、重复 ID、非法尺寸和不匹配的端口数必须报告错误。新算法或新符号需在 C++ 中实现并验证。支持一个入料和 2 至 8 个配置式出口。历史物流后缀继续兼容。

## 独立构建与验证

在仓库根目录执行下列命令。显式选择新版项目，防止 xmake 向上查找父目录。单独复制 src_refactor 后也可以在该目录运行 python3 validate.py，无需原版源码或测试数据。

```bash
cd src_refactor
xmake f -P . -m debug
python3 validate.py
xmake run -P . AutoFlotationSheetRefactor
```

Qt SDK 未被自动发现时，配置命令可追加 `--qt=/path/to/qt`。验证程序先运行 check_layers.py，按 xmake.lua 中 layers 的顺序检查直接引用、私有头泄漏及反向依赖，然后构建并运行无界面计算、流程图、连接编辑、项目会话、画布控制器、结果指标、设备集成和启动测试。静态检查覆盖显式 include，无法证明运行时回调之间没有循环。

新版应用名和组织名均为 AutoFlotationSheetRefactor，单独存储偏好与模板。已有项目可用“打开”导入。新版保存自定义设备时写入 definitionId 和兼容的内置 kind，缺少配置仍可显示和计算。旧版重新保存可能丢弃新增字段，应使用项目副本进行对照测试。

## 固定回归数据与样例启动

从 `46372d1` 起，[独立验证脚本](../src_refactor/validate.py) 从 [xmake.lua](../src_refactor/xmake.lua) 发现测试目标。默认运行 10 个专项测试和 [17 组回归测试](../src_refactor/tests/regression)，再检查空白启动和三份固定项目启动。原版的测试代码与数据保留作对照。独立版直接链接自己的模块，开发和运行测试都不需要读取 Git 历史、临时转发头或原版目录。

[资源清单](../src_refactor/tests/fixtures/projects.qrc) 同时供 Qt 资源编译和 Python 验证脚本读取。依赖特定项目内容的测试通过 `:/fixtures/` 加载嵌入的只读样例。项目编解码、流程图和设备往返测试读取清单中的同一批文件。

| 固定项目 | 来源 | 需要保持的行为 |
|---|---|---|
| [ball-mill-five-recycles.afs.json](../src_refactor/tests/fixtures/ball-mill-five-recycles.afs.json) | `91d8775` 的 `tests/test.json` | 球磨机入口五条回流支路，画布和 SVG 均有九处跨线桥。全流程唯一外部入料为 `12:feed`，来源汇合点不产生虚假外部入料 |
| [copy-move.afs.json](../src_refactor/tests/fixtures/copy-move.afs.json) | `d506121` 的复制移动项目 | 复制、移动、模板存取和预览保留线路几何 |
| [v23-project.afs.json](../src_refactor/tests/fixtures/v23-project.afs.json) | `d506121` 的 v23 项目 | 读取真实旧存档并迁移方案文字标注 |

日常样例可用 `python3 validate.py ../tests/test.json` 追加启动检查。额外路径只参与打开项目的冒烟测试。不要用日常样例覆盖固定数据。新增场景时给文件取描述用途的名称，加入资源清单并记录需要保留的断言。

新增回归组时在 `tests/regression/<名称>_test/` 放入一个入口和相关检查，用 `regression("名称_test", 依赖列表, 选项)` 注册。只有需要项目资源的组开启 `fixtures=true`。白盒测试按需通过 `internal` 指定模块，避免将私有头暴露给应用。设备命令的无界面检查由 `headless_test` 负责，计算断言集中在 `calculation_service_test`。

独立交付时只复制 `src_refactor`，排除 `build` 和 `.xmake`，在空目录中重新配置并执行无参数验证。具体命令见[独立版说明](../src_refactor/README.md)。仓库工作区另加日常样例的启动检查。原版验证入口仍采用原版样例和断言。

**独立验收**　`39c3eab` 在 Linux x86_64、Qt 6.11.1 下通过 23 层引用检查。空目录仅含独立版源码和配套文件，重新配置 Debug 构建后，27 组测试、空白启动及三份固定样例启动均通过。工作区另通过日常样例启动检查。动态链接检查确认项目编解码和方案控制器测试的 Qt 依赖均只有 QtCore，历史回放测试未链接 QtWidgets。

## 用配置新增设备

将 [示例](../src_refactor/examples/custom-screen.json) 复制到 Qt 的 AppConfigLocation 下的 equipment 目录。Linux 默认路径为 `~/.config/AutoFlotationSheetRefactor/AutoFlotationSheetRefactor/equipment/`。启动时按文件名加载每个不超过 64 KiB 的 JSON 文件，一份文件对应一个设备。失败原因写入操作日志。重新启动后在流程菜单的自定义设备组中查看。

| 字段 | 支持范围 |
|---|---|
| id | 小写字母开头，可包含小写字母、数字和连字符，最多 64 字符，不能与已登记 ID 重复 |
| name | 1 至 80 字符，作为初始设备名称 |
| inputs、outputs | 1 个入口，2 至 8 个出口。省略 ports 时仅支持 2 或 3 个分选出口 |
| balanceModel | separation 按物料守恒分选，split 按固定比例分流 |
| ports | 从左至右的出口数组，长度等于 outputs。每项含 id、role，分流时还须提供 percent |
| symbol | screening 或 flotation |
| defaultWidth、defaultHeight | 宽 160 至 720，高 30 至 5000 |

### 配置式出口的接口和调用规则

[四路分流器](../src_refactor/examples/four-way-split.json)把入料按 10%、20%、30%、40% 分配给四条支路。干量为 100、品位为 2% 时，东线干量为 30，组分质量为 0.6。若要用作四产品筛，将 balanceModel 改成 separation，删除每个出口的 percent，并更换设备 id 与名称。

1. 设备配置与存档共用 [readConfiguredOutputs](../src_refactor/core/private/core/UnitRegistry.cpp)。入口固定为 feed，ports 只声明出口。出口 id 遵循设备 id 的字符和长度规则，在设备内唯一，保留 feed 和 output。role 是显示角色，去除首尾空格后不得为空，原文最多 80 字符。分流比例均须大于 0 且小于 100，总和与 100 的偏差不超过 1e-9 个百分点。
2. [ProcessGraph](../src_refactor/process/private/process/ProcessGraph.cpp) 用设备 ID 和出口 ID 生成物流 ID，例如 `1:east`。拓扑层只按本次快照的顺序分配端口编号。每个端口对应一条物流，求解器对干量和每个组分使用同一组比例。分选模型不施加比例约束，需要足够的实测值才能求解。
3. 画布按顺序等距布置出口，宽度变化时各支路跟随自身锚点。复制时替换设备 ID，保留出口 ID。测量、药剂、标注和线长按稳定标识关联。旧设备继续使用 left、middle、right，历史存档无需改写。
4. 新存档以 `configured-screening` 或 `configured-flotation` 标识配置式设备，内嵌出口列表、数量和模型，不依赖本机设备配置。旧程序会拒绝未知类型，避免丢失出口。修改配置文件只影响以后创建的实例。当前未扩展独立多入料或运行时端口编辑。

扩展现有组合只需新增配置。新增真正的符号或计算行为时需要修改注册逻辑、图形策略或求解规则，同时补充独立测试。不要让配置文件执行脚本。

## 流程模型与布局边界

[ProcessDesign](../src_refactor/process/include/process/ProcessGraph.h) 组合两份值数据。graph 保存设备、普通连接、产品合流和入料汇合。layout 按设备 ID 保存坐标、尺寸、直径及线长，按来源物流 ID 保存路线，按合流 ID 保存手动高度。改变布局不修改 graph。分支顺序影响布线，不能随意重排。

- 无界面读取时，先解析项目 JSON，再调用 `ProcessJson::read(root, design, &error, &snapshot)`。成功时同时得到设计和快照。失败时保留原输出。这里只处理 v23 和 v24 的流程区段，涉及方案、文字和样式时应使用 `ProjectCodec::decode`。
- 修改连接时，向 ProcessCommandDispatcher 提交类型化命令。校验拒绝端口复用、悬空引用、重复节点和非法支路，但允许回路与尚未填完测量的流程。求解可行性由计算层判断。
- 交互编辑时，FlowsheetScene 持有已提交的连接关系。读取 processGraph() 时合入当前设备属性。计算直接读取该图，保存经 CanvasTopologyBuilder::capture(scene) 追加布局，再由 ProcessJson::write(design, root) 更新四个流程数组。调用者负责其余项目字段和版本。
- 恢复时先在 QtCore 层校验，再把图元建在临时场景。全部连接恢复成功后才转移到当前场景，避免清空活动项目后再发现错误。已计算方案直接复用解析时的快照。用户拖拽时的自动连线判断不应重新决定已存档的连接类型。

### 验证记录

`7ff8414` 在 Linux 上通过 20 层依赖检查。[process_graph_test](../src_refactor/tests/ProcessGraphTest.cpp) 的 Qt 动态依赖仅有 QtCore，覆盖布局无关性、无效连接、回流、流程往返和物料平衡。[equipment_test](../src_refactor/tests/EquipmentTest.cpp) 比对无界面读取与重建后画布的端口、物流、坐标及路线，并检查失败时项目不变。

另用原版 CanvasTopologyBuilder 对照当前三个项目样例及 `91d8775:tests/test.json`，节点和物流顺序、端口、报表、产品和终端描述均一致。最大样例含 74 个节点、118 条物流。沿用首轮临时兼容构建，17 组测试全部通过。

## 连接编辑协议

[命令声明](../src_refactor/process/include/process/ProcessCommand.h)只使用值和稳定 ID。来源使用完整物流 ID，包括合流的 `:output`。目标使用设备 ID。不同项目中的相同 ID 不能相互引用，画布入口先检查图元所属场景。

| 命令 | 调用规则 |
|---|---|
| ConnectStream | Automatic 根据连通性与入料占用选择直连或追加来源。Direct 强制直连，Additional 强制追加。可能新建汇合点时提供唯一 junctionId |
| DisconnectStream | 断开指定产品或合流输出的直接下游 |
| MergeProducts、ExtendMerge、SplitMerge | 创建、扩展或拆分产品合流，保留各支路次序 |
| DisconnectFeed | 提供附加来源 ID 时只移除该来源，留空时拆除汇合点。最后一个附加来源移除后恢复主入料 |
| SetExternalFeed | 修改外部入料标志，供恢复模板等操作使用 |
| RemoveUnits | 一次提交全部设备 ID。缺失或重复 ID 使整条命令失败，删除主来源时保留其他回流并恢复外部入料 |

无界面调用示例

```cpp
QString error;
auto next = afs::ProcessCommandDispatcher::prepare(
    graph, afs::ConnectStream{"1:left", "2", afs::ConnectionMode::Automatic, "feed-merge-1"},
    &error);
if (next) graph = std::move(*next);
```

prepare 在副本上编辑并校验，失败返回空值和错误信息。界面通过 [FlowsheetScene 的命令入口](../src_refactor/editor/private/editor/FlowsheetSceneConnections.cpp) 提交，禁止直接写图元的连接指针。[图元同步](../src_refactor/editor/private/editor/FlowsheetSceneProjection.cpp)复用仍存在的节点，按依赖逆序解除引用再删除图元。校验通过后才允许移动对齐。成功发布 topologyChanged 时，模型和画布都已更新。恢复项目使用同一套图元同步逻辑。

批量操作使用可嵌套的 FlowsheetScene::EditScope。最外层退出时优先发送一次拓扑通知，仅有几何变化时发送一次几何通知。空操作不通知。流程组粘贴与模板插入前后分别提交撤销检查点。批量作用域只合并通知，各条命令仍单独校验，提前退出会保留并通知已成功的编辑。多选删除是一条 RemoveUnits 命令，整条通过或整条拒绝。

设备名称、分流比例和几何仍由图元提供。尚未将所有属性纳入独立会话。禁止绕过 FlowsheetScene 直接移除有关联的图元或调用基类 clear() 清空活动流程。

### 命令验证记录

`3ed8218` 在 Linux 上通过 20 层引用检查、QtCore 命令测试、[图元与批量编辑测试](../src_refactor/tests/ConnectionCommandsTest.cpp)、设备集成及四份项目启动验证。沿用首轮临时兼容构建，17 组测试通过。失败路径覆盖跨画布连接、重复端口、无效来源及包含未知 ID 的多选删除，检查项目序列化结果和变更通知数量。

## 已落地的设备命令

菜单以值捕获 definitionId，画布控制器持有注册表。界面加载配置、收集分流比例并获取视口中心。画布控制器分配实例 ID，向 [EquipmentController](../src_refactor/controllers/include/app/EquipmentController.h) 提交 [AddUnitCommand](../src_refactor/contracts/include/contracts/AddUnitCommand.h)，控制器检查定义、坐标、实例 ID 和比例，再同步调用注入的 Insert。注册表必须比控制器长寿，接收端负责 ID 唯一性。成功后画布发出 topologyChanged，失败不得写入或发布事件。测试使用内存容器替代场景。连接命令见上节。

## 画布编辑与选择协议

[CanvasController](../src_refactor/session/include/app/CanvasController.h) 和 [CanvasClipboard](../src_refactor/session/include/app/CanvasClipboard.h) 由同一个 ProjectSession 持有。两者只接收所需依赖，在 QApplication 下可直接构造会话测试。它们不持有主窗口、表格面板或视图。窗口负责快捷键、确认框、视口移动和消息展示。

| 请求 | 调用规则 |
|---|---|
| 创建设备与编辑属性 | 调用 addEquipment、apply、renameUnit 或 renameStream。属性编辑携带 properties() 返回的 objectKey，控件刷新时重新取值。改名刷新物流显示，保留计算结果。 |
| 删除设备 | 用 selectedUnits() 的值构造确认消息，确认后传 ID 列表给 removeUnits。命令校验通过后才发出 unitsAboutToBeRemoved 清理图形标注。成功后按剩余物流清除失效数据。 |
| 画布选择 | tableSelectionChanged 发出设备 ID 集和首个所选图元关联的物流 ID。窗口同步更新筛选和行选择。回调不得延迟回发定位命令。 |
| 表格或问题定位 | selectStream 或 locateIssue 返回可选的场景坐标。定位期间同步阻止反向表格更新，保留行筛选。无匹配时保留原选择。 |
| 复制粘贴 | copySelection 识别流程组、文字或单个药剂，kind 决定快捷键粘贴路径。药剂菜单可单独调用 copyReagent 和 pasteReagent。目标物流在写入前重新校验。 |
| 插入模板 | captureTemplate 和 insertTemplate 使用值快照，独立于快捷键剪贴板。模板名称、存储和视口偏移仍由窗口协调。 |

一批粘贴只读取一次场景占用的设备、产品合流和入料汇合 ID，按递增顺序分配空闲数字。流程组、模板和药剂粘贴在写入前后提交历史，整批一步撤销。剪贴板属于会话，同窗口切换文件沿用复制值，不跨窗口共享。

### 方案管理与导出

- [ScenarioController](../src_refactor/controllers/include/app/ScenarioController.h) 处理切换、添加并选中、复制、重命名、删除和对比。文档持有数据及最后一个方案的删除保护。列表与对比对话框读取 [ScenarioState](../src_refactor/contracts/include/contracts/ScenarioState.h) 中的值，避免持有活动文档。没有终端产品时对比返回空值。
- 方案对比、诊断和 Excel 导出统一向 `ProjectController::snapshot()` 请求流程快照。`ExcelDataExporter::namedStreams` 集中处理有名称的物流。默认按项目配置排序，恢复流程顺序使用 `Order::Flow`。窗口只在对话框确认后提交顺序。
- [SceneExport](../src_refactor/export/include/export/SceneExport.h) 根据路径与筛选项解析输出格式，显式扩展名优先。写入期间临时使用白色背景，成功与失败均恢复原背景。窗口负责选择文件、选择倍率、临时切换主题和呈现结果。

`c5ed8db` 在 Linux 和 Qt 6.11.1 下通过 21 层共 229 个文件的直接引用检查、独立验证和四份项目的启动检查。[画布测试](../src_refactor/tests/CanvasControllerTest.cpp)仅链接 session 及其依赖，模拟表格回发定位请求，验证同步期间不会重入。另按首轮记录重新编译并运行 17 组兼容测试，全部通过。

## 结果指标与显示设置

[ResultMetrics.h](../src_refactor/core/include/annotations/ResultMetrics.h) 的 resultMetrics 决定结果卡行序、菜单分组、标签、符号、单位类型、显示范围、精度及项目字段映射。当前四项默认开启，均保留两位小数。

| 项目键 | 菜单名称 | 卡片标签 | 符号 | 显示范围 | 单位 |
|---|---|---|---|---|---|
| showDryMass | 干质量 | 质量 | m | 每条物流 | 项目质量单位 |
| showGrade | 品位 | 品位 | β | 每个组分 | % |
| showOverallYield | 全流程产率 | 产率 | γ | 每条物流 | % |
| showOverallRecovery | 全流程回收率 | 回收率 | ε | 每个组分 | % |

项目可见性由 FlowsheetDocument 持有的 AnnotationTextSettings 统一管理。菜单发出 metricVisibilityChanged，AnnotationManager 按定义更新文档。文档通知菜单静默回显并刷新结果卡。无显示内容时隐藏结果卡。产品名称独立控制。区分实测值与计算值、计算结果边框宽度属于本机 QSettings 偏好，不写入项目或撤销快照。

新增指标时按以下顺序修改并验证。

1. 在 [AnnotationTypes.h](../src_refactor/core/include/annotations/AnnotationTypes.h) 扩展 ResultMetric 和对应的项目布尔字段。字段初值就是旧文件缺省值。在 resultMetrics 登记唯一键和成员指针，保持既有 JSON 键稳定。菜单、可见性切换、JSON 读写按定义遍历，无需逐处添加分支。
2. 在 [AnnotationContentFormatter.cpp](../src_refactor/annotations/private/annotations/AnnotationContentFormatter.cpp) 的 metricValue 映射已有计算结果。新公式由计算层提供。组分数据缺失时不得拿主组分回收率替代，缺失值显示为“—”。质量单位只改变标签，沿用原有数值。
3. 扩展[指标集成测试](../src_refactor/tests/ResultMetricsTest.cpp)的预期文本和数量。覆盖切换、保存重开、组分范围、缺失值、旧文件缺省和非法类型。需要额外标记实测来源时，单独验证边框规则。

`a7fa4ca` 在 Linux 和 Qt 6.11.1 下通过 21 层共 230 个文件的直接引用检查、独立验证与四份项目启动检查。按首轮临时构建方式重新编译并运行原有 17 组测试，全部通过。

## 增量撤销协议

[任务 13](UndoBenchmark.md)已覆盖设备改名、移动、尺寸与测量。历史层用同一个 `AppliedCommand<State>` 管理局部命令和完整快照，首次入栈跳过已生效的编辑，后续回放按方向应用前后状态。所有命令共用一个撤销栈、保存点和 200 ms 合并计时器。

### 设备改名

| 调用方 | 接口与边界 |
|---|---|
| 会话层 | 入口仍为 `CanvasController::renameUnit(objectKey, name)`。调用编辑器生成变更，成功后交给历史管理器执行。 |
| 编辑器 | `CanvasProperties::planUnitRename` 核验单选对象与键，返回只含 ID 和前后名称的 `UnitRename`。规范化后相同则忽略。执行和回放经 `setUnitName` 按稳定 ID 定位，不依赖当前选择或历史图元指针。 |
| 历史层 | `ProjectUndoManager::renameUnit` 先提交其他待处理编辑。连续改同一设备保留首次旧值与最后新值。首次入栈跳过重复执行，撤销和重做时更新当前快照基线。 |
| 持久化层 | `ProjectSerializer::isUnitRename` 在旧快照中替换目标名称，再与新快照逐字节比较。只有完全吻合才保存局部命令，其他差异一律回退到完整快照。流程字段由 `ProcessJson` 解释。 |
| 项目与计算控制器 | 正向改名及回放均发出 `unitRenamed`。会话重新生成物流描述，更新表格、属性面板与计算快照。仅显示信息变化时用 `Change::LabelsOnly` 保留预览，默认输入变化仍清除预览。 |

**混合编辑边界**　先改测量再改名时，测量先独立提交。先改名后在合并窗口内调整测量、布局或拓扑时，合并为一个完整快照，撤销一次恢复两项。改回初始状态不入栈。新建和打开项目会清除待合并的改名。不要仅根据 `hasPending()` 跳过序列化检查，直接操作图元仍可能产生未通知的变更。

### 设备移动与尺寸

1. 编辑器沿用拖动与联动流程。`geometryChanged` 同时提示历史层检查布局差异并登记检查点。一次提交只比较合并前后的最终状态。
2. 持久化层委托[流程编解码层](../src_refactor/flowio/private/flowio/ProcessJsonEdits.cpp)检验两个项目快照。允许设备位置、宽度、球磨机直径、入料线长度、出口线长度、已有汇流线高度及已有回流分支路径坐标变化，至少一台设备发生变化。混入测量、拓扑变化或新增、取消手动路径时，整步回退到完整快照。
3. 历史命令保存[移动状态](../src_refactor/process/include/process/UnitMovement.h)，按设备 ID、汇流点 ID、回流点和来源物流 ID 记录发生变化的绝对坐标。产品线的路径高度相对源设备定位，随父图元移动，不叠加场景偏移。
4. `FlowsheetScene::applyMovement` 先查齐目标，再临时关闭联动和逐设备布线刷新。回放结束统一刷新连接并发出一次几何变更通知，保留选择、标注跟随和计算缓存。历史层禁止回放期间重复登记，并更新下一次快照的起点。

### 方案测量

[ProjectCodec::measurementEdit](../src_refactor/projectio/private/projectio/ProjectScenarioReader.cpp) 核对完整项目前后状态，仅允许当前方案的测量与计算标记变化。命令按方案 ID 和物流 ID 保存变化的行，空记录与已删除记录分别处理。回放时 [SceneHistoryTarget](../src_refactor/session/private/app/SceneHistoryTarget.cpp) 更新目标行，若原状态已计算则重算当前方案。切换方案、修改拓扑或混入其他字段时保留整份快照。

追加新命令时参照[交错回放与保存点测试](../src_refactor/tests/CanvasControllerTest.cpp)。

## 首轮验证记录

Linux x86_64、Qt 6.11.1，验证版本为 cb2d0cb。独立验证脚本通过直接依赖检查、QtCore 计算与命令测试、设备测试，以及空白项目和 v23、v24 样例的启动检查。无界面测试程序的 Qt 动态依赖仅有 QtCore。

另用临时兼容构建将原有 17 组测试链接到新版静态库，全部通过。该对照实验独立于 validate.py。测试所需的五路回流样例来自 `git show 91d8775:tests/test.json`，覆盖的是临时测试目录中的副本。ObjectPropertyChecks.cpp 使用编译选项 `-include editor/CanvasProperties.h` 补齐以前由属性面板间接引入的声明。未修改原版测试。以上是早期对照实验的条件。新版自任务 01 起使用[固定回归数据](#固定回归数据与样例启动)。
