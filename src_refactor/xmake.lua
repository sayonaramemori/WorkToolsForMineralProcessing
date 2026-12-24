set_project("AutoFlotationSheetRefactor")
set_languages("c++20")
add_rules("mode.debug", "mode.release")

local headless = {process=true, flowio=true, projectio=true, core=true, topology=true, model=true, contracts=true,
                  document=true, calculation=true, controllers=true}
local layers = {
    {"core"},
    {"topology"},
    {"model", "core", "topology"},
    {"process", "core", "model", "topology"},
    {"history", "process", "model"},
    {"flowio", "core", "process"},
    {"projectio", "core", "flowio", "process", "model"},
    {"contracts", "model"},
    {"document", "core", "model", "topology"},
    {"calculation", "contracts", "document", "model", "topology"},
    {"controllers", "core", "calculation", "contracts", "document", "model"},
    {"graphics", "core"},
    {"editor", "contracts", "graphics", "process"},
    {"adapters", "process", "editor", "graphics", "model"},
    {"annotations", "core", "document", "editor", "graphics", "topology"},
    {"persistence", "projectio", "flowio", "process", "adapters", "calculation", "document", "editor"},
    {"clipboard", "annotations", "core", "document", "editor", "graphics"},
    {"templates", "clipboard", "contracts", "document", "editor", "graphics", "persistence"},
    {"export", "core", "document", "model"},
    {"preferences"},
    {"ui", "contracts", "core", "model"},
    {"session", "projectio", "calculation", "adapters", "annotations", "clipboard", "controllers", "core", "document", "editor", "graphics", "history", "model", "persistence"},
    {"app", "adapters", "annotations", "calculation", "clipboard", "controllers", "core", "document", "editor", "export", "graphics", "history", "preferences", "session", "templates", "ui"},
}
for _, parts in ipairs(layers) do
    local name = table.remove(parts, 1)
    target(name)
        if name == "model" then
            set_kind("headeronly")
        else
            add_rules("qt.static")
            if name == "history" then add_frameworks("QtGui")
            elseif not headless[name] then add_frameworks("QtGui", "QtWidgets") end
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
    add_files("tests/EquipmentControllerTest.cpp")
    set_targetdir("build/tests")

target("equipment_test")
    set_default(false)
    add_rules("qt.widgetapp")
    add_frameworks("QtSvg")
    add_deps("app")
    add_files("tests/EquipmentTest.cpp")
    set_targetdir("build/tests")

target("scenario_controller_test")
    set_default(false)
    add_rules("qt.console")
    add_deps("controllers")
    add_files("tests/ScenarioControllerTest.cpp")
    set_targetdir("build/tests")

target("history_target_test")
    set_default(false)
    add_rules("qt.console")
    add_frameworks("QtGui")
    add_deps("history")
    add_files("tests/HistoryTargetTest.cpp")
    set_targetdir("build/tests")

target("project_codec_test")
    set_default(false)
    add_rules("qt.console")
    add_deps("projectio")
    add_files("tests/ProjectCodecTest.cpp")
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
    add_deps("session", "templates")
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

-- Each regression suite links the same module libraries as the application.
-- Only the suites that inspect implementation details receive private headers.
local function regression(name, deps, options)
    options = options or {}
    target(name)
        set_default(false)
        if options.console then
            add_rules("qt.console")
        else
            add_rules("qt.widgetapp")
            add_frameworks("QtTest")
        end
        if options.svg then add_frameworks("QtSvg") end
        if options.fixtures then add_files("tests/fixtures/projects.qrc") end
        for _, dep in ipairs(deps) do add_deps(dep) end
        for _, layer in ipairs(options.internal or {}) do
            add_includedirs(layer .. "/private")
        end
        add_files("tests/regression/" .. name .. "/*.cpp")
        set_targetdir("build/tests")
    target_end()
end

regression("connection_test", {"editor"})
regression("merge_test", {"editor"})
regression("topology_test", {"topology"}, {console=true, internal={"topology"}})
regression("terminal_input_test", {"adapters", "annotations", "controllers", "preferences", "ui"},
           {internal={"ui"}})
regression("stream_filter_interaction_test", {"app"}, {svg=true, internal={"ui"}})
regression("clipboard_interaction_test", {"app"}, {svg=true, fixtures=true, internal={"annotations", "ui"}})
regression("result_source_interaction_test", {"app"}, {svg=true})
regression("ball_mill_interaction_test", {"app"}, {svg=true, fixtures=true, internal={"editor"}})
regression("thickener_interaction_test", {"app"}, {svg=true, internal={"graphics"}})
regression("workspace_tools_interaction_test", {"app"}, {svg=true, fixtures=true, internal={"ui"}})
regression("closed_loop_test", {"adapters"}, {internal={"topology"}})
regression("canvas_view_test", {"ui"})
regression("export_test", {"export"}, {svg=true})
regression("excel_export_test", {"export"}, {console=true})
regression("project_io_test", {"session"}, {fixtures=true, internal={"topology"}})
regression("calculation_service_test", {"calculation"}, {console=true, internal={"calculation"}})
regression("table_session_test", {"controllers"}, {console=true})

-- Opt-in timing workload. validate.py discovers correctness tests only.
target("undo_benchmark")
    set_default(false)
    add_rules("qt.widgetapp")
    add_deps("session")
    add_files("tests/UndoBenchmark.cpp")
    set_targetdir("build/tests")
