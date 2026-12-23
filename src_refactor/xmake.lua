set_project("AutoFlotationSheetRefactor")
set_languages("c++20")
add_rules("mode.debug", "mode.release")

local headless = {process=true, flowio=true, core=true, topology=true, model=true, contracts=true,
                  document=true, calculation=true, controllers=true}
local layers = {
    {"core"},
    {"topology"},
    {"model", "core", "topology"},
    {"process", "core", "model", "topology"},
    {"flowio", "core", "process"},
    {"contracts", "model"},
    {"document", "core", "model", "topology"},
    {"calculation", "contracts", "document", "model", "topology"},
    {"controllers", "core", "calculation", "contracts", "document", "model"},
    {"graphics", "core"},
    {"editor", "contracts", "graphics", "process"},
    {"adapters", "process", "editor", "graphics", "model"},
    {"annotations", "core", "document", "editor", "graphics", "topology"},
    {"persistence", "flowio", "process", "adapters", "calculation", "core", "document", "editor", "graphics", "model"},
    {"history", "document", "editor", "persistence"},
    {"clipboard", "annotations", "core", "document", "editor", "graphics"},
    {"templates", "clipboard", "contracts", "document", "editor", "graphics", "persistence"},
    {"export", "core", "document", "model"},
    {"preferences"},
    {"ui", "contracts", "core", "model"},
    {"session", "adapters", "annotations", "clipboard", "controllers", "core", "document", "editor", "graphics", "history", "persistence"},
    {"app", "adapters", "annotations", "calculation", "clipboard", "controllers", "core", "document", "editor", "export", "graphics", "history", "preferences", "session", "templates", "ui"},
}
for _, parts in ipairs(layers) do
    local name = table.remove(parts, 1)
    target(name)
        if name == "model" then
            set_kind("headeronly")
        else
            add_rules("qt.static")
            if not headless[name] then add_frameworks("QtGui", "QtWidgets") end
            if name == "export" then add_frameworks("QtSvg") end
            add_files(name .. "/private/**.cpp")
            if name == "app" then remove_files("app/private/main.cpp") end
            if name == "annotations" then add_files("annotations/include/annotations/AnnotationItem.h") end
            if name == "annotations" then add_files("annotations/include/annotations/AnnotationManager.h") end
            if name == "annotations" then add_files("annotations/include/annotations/ReagentAnnotationItem.h") end
            if name == "contracts" then add_files("contracts/include/contracts/TerminalTableSession.h") end
            if name == "controllers" then add_files("controllers/include/app/CalculationController.h") end
            if name == "document" then add_files("document/include/document/FlowsheetDocument.h") end
            if name == "editor" then add_files("editor/include/editor/FlowsheetScene.h") end
            if name == "history" then add_files("history/include/history/ProjectUndoManager.h") end
            if name == "session" then add_files("session/include/app/ProjectController.h") end
            if name == "session" then add_files("session/include/app/CanvasController.h") end
            if name == "ui" then add_files("ui/include/ui/CalculationIssuesDock.h") end
            if name == "ui" then add_files("ui/include/ui/FlowTemplateDock.h") end
            if name == "ui" then add_files("ui/include/ui/ObjectPropertiesDock.h") end
            if name == "ui" then add_files("ui/include/ui/ResultMetricMenu.h") end
            if name == "ui" then add_files("ui/include/ui/TerminalProductDock.h") end
            if name == "ui" then add_files("ui/include/ui/WorkspaceSidebar.h") end
            if name == "ui" then add_files("ui/private/ui/TerminalProductTableModel.h") end
        end
        add_includedirs(name .. "/include", {public=true})
        if name ~= "model" then add_includedirs(name .. "/private") end
        for _, dep in ipairs(parts) do add_deps(dep) end
    target_end()
end
target("AutoFlotationSheetRefactor")
    add_rules("qt.widgetapp")
    add_frameworks("QtSvg")
    add_deps("app")
    add_files("app/private/main.cpp")
    set_targetdir("build/bin")

target("headless_test")
    set_default(false)
    add_rules("qt.console")
    add_deps("controllers")
    add_includedirs("calculation/private")
    add_files("tests/CalculationServiceTest.cpp")
    set_targetdir("build/tests")

target("equipment_test")
    set_default(false)
    add_rules("qt.widgetapp")
    add_frameworks("QtSvg")
    add_deps("app")
    add_files("tests/EquipmentTest.cpp")
    set_targetdir("build/tests")

target("process_graph_test")
    set_default(false)
    add_rules("qt.console")
    add_deps("flowio", "calculation")
    add_files("tests/ProcessGraphTest.cpp")
    set_targetdir("build/tests")

target("connection_commands_test")
    set_default(false)
    add_rules("qt.widgetapp")
    add_frameworks("QtTest")
    add_deps("history", "clipboard", "templates")
    add_files("tests/ConnectionCommandsTest.cpp")
    set_targetdir("build/tests")

target("project_session_test")
    set_default(false)
    add_rules("qt.widgetapp")
    add_frameworks("QtTest", "QtSvg")
    add_deps("app")
    add_files("tests/ProjectSessionTest.cpp")
    set_targetdir("build/tests")

target("canvas_controller_test")
    set_default(false)
    add_rules("qt.widgetapp")
    add_frameworks("QtTest")
    add_deps("session")
    add_files("tests/CanvasControllerTest.cpp")
    set_targetdir("build/tests")

target("result_metrics_test")
    set_default(false)
    add_rules("qt.widgetapp")
    add_frameworks("QtTest", "QtSvg")
    add_deps("app")
    add_files("tests/ResultMetricsTest.cpp")
    set_targetdir("build/tests")
