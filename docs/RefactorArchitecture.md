# 独立版抽象手册

## 调用规则

一个一级业务目录对应一个编译层。层内的 private/ 和 include/ 分别放实现和公开契约，二级子目录按职责组织。实现只能直接访问本层实现。跨层只能通过依赖表列出的公开头、值对象、命令和注入的接口协作。禁止相对路径穿透、包含 cpp、依赖原版 src 或从底层反查窗口。Qt 与标准库属于外部依赖。

同层调用约束的对象是私有实现。跨层公开 API 仍有编译依赖。需要替换的行为由调用方声明端口，装配层注入实现。纯值、确定性算法及已有 Qt 控件可直接使用其公开 API。不要为每个值类型创建虚基类。

## 功能分层

| 层 | 唯一职责与入口 | 禁止事项 |
|---|---|---|
| core | 设备、化学式、标注值 | 不保存场景指针 |
| topology | TopologyGraph、校验和 OpenCircuitCalculator | 不读文档或 Widgets |
| model | 方案、测量、物流描述和快照值 | 不持有可编辑文档 |
| contracts | 表格会话和面板显示值 | 不构造控制器 |
| document | FlowsheetDocument 管理方案、测量、共享设置和计算结果 | 不操作图元 |
| graphics | 图元、几何、符号和画布宿主端口 | 不引用具体编辑器 |
| editor | FlowsheetScene 管理连接、移动、选择及布线 | 不调用求解器 |
| process | ProcessGraph 校验连接并生成计算快照，ProcessLayout 保存几何 | 不持有图元或文档 |
| flowio | ProcessJson 读写项目中的流程与布局 | 不调用场景、计算服务或 UI |
| adapters | CanvasTopologyBuilder 提取流程设计或定位索引 | 不写入测量，不重复实现连接规则 |
| annotations | 标注锚点、格式和交互 | 不改拓扑 |
| calculation | 输入装配、多组分计算、诊断 | 不读取场景 |
| persistence | 项目格式、校验、恢复与版本兼容 | 不弹窗 |
| history | 撤销、重做、保存点 | 不定义项目格式 |
| clipboard | 流程组、药剂和模板 | 不复用原图元的地址 |
| export | 图像、SVG、Excel | 不改变项目 |
| preferences | 主题、最近项目 | 不写项目格式 |
| ui | 控件、表格、对话框、预览 | 不读取活动文档或访问项目服务 |
| controllers | 处理表格命令、计算预览 | 不依赖窗口或停靠面板 |
| app | 唯一的窗口装配和应用入口 | 不实现求解公式 |

## 已确定的技术决策

保留 C++20、Qt 6 和 xmake。六边形架构的边界放在业务行为与外围实现之间。核心可执行无界面测试，允许 QString、QVector、QHash、QUuid 和 QPointF。实体、命令、测量、快照及计算结果采用可复制的值类型，组合设备能力。只有需要生命周期或通知的会话和控制器使用 QObject。优先使用 std::optional、std::variant、明确所有权的智能指针。

| 编译权限 | 层 |
|---|---|
| QtCore | core、model、process、flowio、topology、contracts、document、calculation、controllers |
| QtGui | 颜色转换、符号绘制、路径等表现细节 |
| QtWidgets | ui、graphics、editor、annotations、app 及依赖场景的适配器 |
| QtSvg | 导出实现和最终链接 |

目标是让项目编解码仅依赖 QtCore。现阶段 persistence 还包含场景恢复，history 使用场景快照，clipboard 有图元引用，不能视为纯领域库。迁移顺序为先提取纯数据编解码，再替换场景恢复和历史快照。不要给这些过渡模块增加新业务规则。

## 接口和调用顺序

1. 读写分离。表格调用 TerminalTableSession::snapshot() 读取只读状态，通过 submit(TableCommand) 提交写请求。快照引用只在下一次变更前有效。方案对比使用值快照，属性、问题和模板列表仅接收显示值。
2. 命令入口校验稳定 ID、约束和参数。失败返回错误，不发布成功事件。一次批量编辑合并为一个撤销单元。画布现有直接编辑路径逐步迁移，禁止新增 UI 直写文档的捷径。
3. 项目会话内使用类型化 Qt 信号。拓扑变更使各方案结果失效，测量变更仅影响当前方案，几何和选择变化不重算。订阅者依据 ID 重新读取状态，禁止全局事件单例和在刷新中重发原命令。
4. 计算接收拓扑快照及测量，生成结果值。预览不写入项目，正式计算由应用层提交。持久化、导出和选择定位均不得成为计算入口的依赖。
5. 按稳定 ID 关联设备、布局和图形。ProcessUnit 管理类型和端口，UnitLayout 管理坐标与尺寸，ProcessLayout 管理设备布局和手动路线，图元负责显示和交互。目前 FlotationUnit 是兼容载体，既有位置字段随存档保留。禁止在设备定义中存储图元指针。
6. 画布图元只经 CanvasGeometryHost、CanvasConnectionHost 请求宿主操作。装配层先建文档和场景，后建控制器及视图，退出按相反顺序断开订阅。不要缓存可能在撤销恢复时销毁的图元。

## 设备扩展协议

采用注册表、组合、策略和受限 JSON 配置。内置设备有不可变的稳定键。新增同类设备复用既有端口组合、绘制及平衡策略，用独立 ID 保存配置身份。配置只能声明数据，不能执行代码。未知策略、重复 ID、非法尺寸和不匹配的端口数必须报告错误。新算法或新符号需在 C++ 中实现并验证。现有端口仅支持一个入料和最多三个产品，四产品筛在通用端口完成前须拒绝。历史物流后缀继续兼容。

## 独立构建与验证

在仓库根目录执行下列命令。显式选择新版项目，防止 xmake 向上查找父目录。单独复制 src_refactor 后也可以在该目录运行 python3 validate.py，无需原版源码或测试数据。

```bash
cd src_refactor
xmake f -P . -m debug
python3 validate.py ../tests/v23-project.afs.json ../tests/test.json
xmake run -P . AutoFlotationSheetRefactor
```

Qt SDK 未被自动发现时，配置命令可追加 `--qt=/path/to/qt`。验证程序先运行 check_layers.py，按 xmake.lua 中 layers 的顺序检查直接引用、私有头泄漏及反向依赖，然后构建并运行无界面计算、设备集成和启动测试。静态检查覆盖显式 include，无法证明运行时回调之间没有循环。

新版应用名和组织名均为 AutoFlotationSheetRefactor，单独存储偏好与模板。已有项目可用“打开”导入。新版保存自定义设备时写入 definitionId 和兼容的内置 kind，缺少配置仍可显示和计算。旧版重新保存可能丢弃新增字段，应使用项目副本进行对照测试。

## 用配置新增设备

将 [示例](../src_refactor/examples/custom-screen.json) 复制到 Qt 的 AppConfigLocation 下的 equipment 目录。Linux 默认路径为 `~/.config/AutoFlotationSheetRefactor/AutoFlotationSheetRefactor/equipment/`。启动时按文件名加载每个不超过 64 KiB 的 JSON 文件，一份文件对应一个设备。失败原因写入操作日志。重新启动后在流程菜单的自定义设备组中查看。

| 字段 | 支持范围 |
|---|---|
| id | 小写字母开头，可包含小写字母、数字和连字符，最多 64 字符，不能与已登记 ID 重复 |
| name | 1 至 80 字符，作为初始设备名称 |
| inputs、outputs | 1 个入口，2 或 3 个出口 |
| balanceModel | separation |
| symbol | screening 或 flotation |
| defaultWidth、defaultHeight | 宽 160 至 720，高 30 至 5000 |

扩展现有组合只需新增配置。新增真正的符号或计算行为时需要修改注册逻辑、图形策略或求解规则，同时补充独立测试。不要让配置文件执行脚本。

## 流程模型与布局边界

[ProcessDesign](../src_refactor/process/include/process/ProcessGraph.h) 组合两份值数据。graph 保存设备、普通连接、产品合流和入料汇合。layout 按设备 ID 保存坐标、尺寸、直径及线长，按来源物流 ID 保存路线，按合流 ID 保存手动高度。改变布局不修改 graph。分支顺序影响布线，不能随意重排。

- 无界面读取时，先解析项目 JSON，再调用 `ProcessJson::read(root, design, &error, &snapshot)`。成功时同时得到设计和快照。失败时保留原输出。这里只处理 v23 和 v24 的流程区段，项目方案、文字和样式仍由 persistence 处理。
- 无界面修改时，在设计副本中编辑连接，调用 `canonicalize()` 统一顺序，再调用 `graph.snapshot(&error)`。仅在校验通过后替换原设计。校验拒绝端口复用、悬空引用、重复节点和非法支路，但允许回路与尚未填完测量的流程。求解可行性由计算层判断。
- 交互编辑目前仍由画布接收。计算和保存经 `CanvasTopologyBuilder::capture(scene)` 取值。计算只读 graph，保存由 `ProcessJson::write(design, root)` 更新四个流程数组，调用者负责其余项目字段和版本。不要同时维护可写的场景副本和可写的缓存图。
- 恢复时先在 QtCore 层校验，再把图元建在临时场景。全部连接恢复成功后才转移到当前场景，避免清空活动项目后再发现错误。已计算方案直接复用解析时的快照。用户拖拽时的自动连线判断不应重新决定已存档的连接类型。

### 验证记录

`7ff8414` 在 Linux 上通过 20 层依赖检查。[process_graph_test](../src_refactor/tests/ProcessGraphTest.cpp) 的 Qt 动态依赖仅有 QtCore，覆盖布局无关性、无效连接、回流、流程往返和物料平衡。[equipment_test](../src_refactor/tests/EquipmentTest.cpp) 比对无界面读取与重建后画布的端口、物流、坐标及路线，并检查失败时项目不变。

另用原版 CanvasTopologyBuilder 对照当前三个项目样例及 `91d8775:tests/test.json`，节点和物流顺序、端口、报表、产品和终端描述均一致。最大样例含 74 个节点、118 条物流。沿用首轮临时兼容构建，17 组测试全部通过。

## 已落地的设备命令

菜单以值捕获 definitionId，当前窗口持有注册表。界面只负责收集分流比例、分配实例 ID 和获取视口中心。向 [EquipmentController](../src_refactor/controllers/include/app/EquipmentController.h) 提交 [AddUnitCommand](../src_refactor/contracts/include/contracts/AddUnitCommand.h)，控制器检查定义、坐标、实例 ID 和比例，再同步调用注入的 Insert。注册表必须比控制器长寿，接收端负责 ID 唯一性。成功后画布发出 topologyChanged，失败不得写入或发布事件。测试使用内存容器替代场景。其他画布编辑命令还在迁移中。

## 首轮验证记录

Linux x86_64、Qt 6.11.1，验证版本为 cb2d0cb。独立验证脚本通过直接依赖检查、QtCore 计算与命令测试、设备测试，以及空白项目和 v23、v24 样例的启动检查。无界面测试程序的 Qt 动态依赖仅有 QtCore。

另用临时兼容构建将原有 17 组测试链接到新版静态库，全部通过。该对照实验独立于 validate.py。测试所需的五路回流样例来自 `git show 91d8775:tests/test.json`，覆盖的是临时测试目录中的副本。ObjectPropertyChecks.cpp 使用编译选项 `-include editor/CanvasProperties.h` 补齐以前由属性面板间接引入的声明。未修改原版测试。原版测试样例隔离仍由待办 01 跟踪。
