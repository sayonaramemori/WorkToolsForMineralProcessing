# AutoFlotationSheetRefactor

本目录是可以单独复制和构建的 Qt 6 项目，包含应用、分层检查、自动化测试和固定项目样例。构建需要支持 C++20 的编译器、xmake、Python 3 和 Qt 6 SDK，含 Widgets、Svg 和 Test 模块。

## 构建与运行

在本目录运行命令。显式指定 `-P .` 可避免误用父目录的 xmake 项目。

```bash
xmake f -P . -m debug
xmake build -P . AutoFlotationSheetRefactor
xmake run -P . AutoFlotationSheetRefactor
```

Qt SDK 未被自动发现时，在配置命令中追加 `--qt=/path/to/qt`。新版单独存放偏好和模板。验证旧项目时建议使用项目副本，v23 项目另存为 v24。

## 设备形象图

在「流程编辑」中选择「添加高压辊磨机」或「添加搅拌槽」。[两种设备](examples/preparation.png)均为顶部入料、底部单路出料，按干矿量和组分质量守恒计算。调整宽度时图形等比例缩放。搅拌槽与原有的混料桶是独立设备。

[查看 26 种内置设备](examples/equipment.png)。预览采用统一的紧凑间距，画布上的设备宽度和线长仍可单独调整。

在「流程编辑 → 添加重选设备 → 添加重介质旋流器」插入[重介质旋流器](examples/dense-medium-cyclone.png)。筒锥轴线与水平线呈 30°，锥尖朝左下。左侧接重产品，右侧接轻产品。角度仅用于图形表达，不参与物料平衡计算。

同一菜单中的[重介质旋流器（镜像）](examples/dense-medium-cyclone-mirrored.png)锥尖朝右下，左侧接轻产品，右侧接重产品。两种方向独立保存，设备名称和标注均保持正向。

在「流程编辑 → 添加筛分分级设备 → 添加旋流器」插入[水力旋流器](examples/hydrocyclone.png)。入料从右侧切向进入筒体，顶部溢流接左侧出口，锥底沉砂接右侧出口。调整宽度会改变出口间距，筒体和锥体的比例保持不变。计算沿用二产品分级的干量和组分守恒模型。

在「流程编辑 → 添加重选设备 → 添加三产品脱介筛」插入[单层双斗脱介筛](examples/three-product-demedium-screen.png)。筛下第一个料斗的合格介质接左侧出口，第二个料斗的稀介质接中间出口，筛上脱介产品从最右侧排出。原有二产品脱介筛保留单斗和两个出口。

## 拖动设备和流程组

选中设备或流程组，按住鼠标左键拖动。按住 `Ctrl` 只沿水平方向移动，按住 `Ctrl + Shift` 只沿竖直方向移动。拖动中可以切换方向，锁定轴以本次拖动起点为准。松开 `Ctrl` 恢复自由拖动。

## 调整设备和线长

选中设备、入料线或出料线后，按 `Ctrl +` 放大，按 `Ctrl -` 缩小。设备宽度最小为 160，球磨机直径最小为 40，入料线和独立出料线最短为 30。选中已连接的出料线时，快捷键调整上下游设备的纵向间距，最小为 50。以上尺寸均不设固定上限，也可以在对象属性中直接输入。

## 共用入料口的布线

多条物流接到同一个设备入料口时，选中要调整的线，左右拖动竖线上的方块，或上下拖动横线上的方块。支路完全竖直时，先左右拖出折弯。线条重叠时，可在属性面板的“当前支路”中按物流 ID 切换，先接入的一条标有“主入料”。属性面板可单独恢复当前支路的自动布线，右键菜单可恢复全部支路。旧项目的主入料路径在手动调整前保持原样。

## 验证

```bash
python3 check_layers.py
python3 validate.py
```

验证脚本执行分层检查、编译、专项测试、回归测试和启动检查。传入额外文件路径可追加项目启动检查。已有固定样例列在 [projects.qrc](tests/fixtures/projects.qrc)。

## 开发入口

- [xmake.lua](xmake.lua) 中的 `layers` 按依赖顺序声明模块。跨目录只能使用已声明依赖的公开头文件。
- [ProjectSession](session/include/app/ProjectSession.h) 负责对象装配及生命周期。[ProjectController](session/include/app/ProjectController.h) 协调项目存取和状态通知。
- [ProjectCodec](projectio/include/projectio/ProjectCodec.h) 在 QtCore 下读写完整项目。[ProcessJson](flowio/include/flowio/ProcessJson.h) 单独处理流程和布局。
- [HistoryTarget](history/include/history/HistoryTarget.h) 定义历史回放接口，具体画布适配器由会话层提供。
- [ScenarioController](controllers/include/app/ScenarioController.h) 管理方案操作。[SceneExport](export/include/export/SceneExport.h) 与 [ExcelDataExporter](export/include/export/ExcelDataExporter.h) 提供导出入口。
