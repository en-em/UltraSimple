#include "app/session_editor.hpp"

#include <exception>
#include <filesystem>
#include <memory>
#include <optional>
#include <utility>

#include "core/control.hpp"
#include "core/evaluator.hpp"
#include "core/expression_text.hpp"
#include "geom/scene.hpp"
#include "io/snapshot.hpp"

namespace ultrasimple::app {
namespace {

ui::LineKind to_line_kind(EditShell::Kind kind) {
    switch (kind) {
        case EditShell::Kind::Output: return ui::LineKind::Output;
        case EditShell::Kind::Error: return ui::LineKind::Error;
        case EditShell::Kind::Question: return ui::LineKind::Question;
    }
    return ui::LineKind::Output;
}

ui::BarWidget to_bar_widget(core::ControlWidget widget) {
    switch (widget) {
        case core::ControlWidget::Slider: return ui::BarWidget::Slider;
        case core::ControlWidget::Field: return ui::BarWidget::Field;
        case core::ControlWidget::Both: break;
    }
    return ui::BarWidget::Both;
}

}  // namespace

SessionEditor::SessionEditor(cmd::Session session)
    : session_(std::move(session)), shell_(session_) {}

ui::CommandReply SessionEditor::submit(const std::string& line) {
    const EditShell::Result result = shell_.submit(line);

    ui::CommandReply reply;
    reply.quit = result.quit;
    reply.model_changed = result.changed;
    reply.open_window = result.open_window;
    for (const EditShell::Line& shell_line : result.lines) {
        reply.lines.push_back({to_line_kind(shell_line.kind), shell_line.text});
    }
    return reply;
}

ui::NewWindow SessionEditor::open_window(const std::string& what) {
    ui::NewWindow window;
    try {
        cmd::Session opened = session_.new_window(what);
        window.file = opened.file().empty() ? std::string("model")
                                            : opened.file().filename().string();
        window.title = "UltraSimple - " + window.file;
        window.editor = std::make_unique<SessionEditor>(std::move(opened));
    } catch (const std::exception& error) {
        window.editor.reset();
        window.error = error.what();
    }
    return window;
}

std::uint64_t SessionEditor::content_version() const {
    return session_.workspace()->change_count();
}

ui::BarData SessionEditor::bar() const {
    ui::BarData data;
    const core::Document& document = session_.active_document();
    data.model = session_.active_file().empty() ? std::string("the model")
                                                : session_.active_file().filename().string();
    core::ChildSource* children = session_.child_source();

    try {
        // The values come from a copy, as the scene's do: evaluating stores its
        // results in the document, and the session's own must stay as the
        // commands left it.
        io::LoadResult copy = io::build_document(io::snapshot(document));
        core::ModelEvaluator evaluator(copy.document, children);
        const bool evaluated = evaluator.evaluate().ok();

        for (const core::Control& control : document.controls()) {
            const core::Parameter* parameter = document.parameter(control.parameter);
            if (parameter == nullptr) {
                continue;  // a pin of a parameter that is gone is not shown
            }
            ui::BarEntry entry;
            entry.name = parameter->name();
            entry.expression = core::to_display_form(document, parameter->source(), children).text;
            if (evaluated) {
                entry.value = evaluator.parameter_value(control.parameter);
            }
            entry.widget = to_bar_widget(control.widget);
            entry.min = control.min;
            entry.max = control.max;
            entry.step = control.step;
            data.entries.push_back(std::move(entry));
        }
    } catch (const std::exception&) {
        data.entries.clear();
    }

    for (const core::Uuid& id : document.parameter_ids()) {
        if (document.find_control(id) == nullptr) {
            data.unpinned.push_back(document.parameter(id)->name());
        }
    }
    return data;
}

std::uint64_t SessionEditor::bar_version() const {
    const std::uint64_t changes = session_.workspace()->change_count();
    const void* model = &session_.active_document();
    if (!bar_started_ || changes != bar_changes_ || model != bar_model_) {
        bar_started_ = true;
        bar_changes_ = changes;
        bar_model_ = model;
        ++bar_counter_;
    }
    return bar_counter_;
}

ui::CommandReply SessionEditor::set_parameter(const std::string& name, const std::string& text,
                                              std::uint64_t gesture) {
    const std::string line = "set " + name + " = " + text;
    const cmd::Outcome outcome =
        gesture != 0 ? session_.execute_line(line, gesture) : session_.execute_line(line);

    ui::CommandReply reply;
    reply.model_changed = outcome.ok;
    if (!outcome.ok || !outcome.message.empty()) {
        reply.lines.push_back(
            {outcome.ok ? ui::LineKind::Output : ui::LineKind::Error, outcome.message});
    }
    return reply;
}

ui::SceneUpdate SessionEditor::build_scene() {
    ui::SceneUpdate update;
    update.warnings = session_.load_warnings();
    try {
        // The scene is that of the VIEWED model, so its submodels are loaded by
        // the viewed model's child source. The session's child_source() belongs
        // to the active model, which 'edit' can change: a source tied to a child
        // would take an instance of that same child for an include loop.
        //
        // The evaluator stores its results in the document it evaluates, and the
        // session's own document must stay as the commands left it, so the scene
        // is built from a copy made through the saved form. The copy reads from
        // the same submodel files as the session.
        io::LoadResult copy = io::build_document(io::snapshot(session_.document()));
        core::ModelEvaluator evaluator(copy.document, session_.viewed_child_source());
        const core::EvaluationReport report = evaluator.evaluate();
        if (!report.ok()) {
            for (const core::EvaluationProblem& problem : report.problems) {
                update.warnings.push_back("the model does not evaluate: " + problem.message);
            }
            return update;
        }

        std::filesystem::path file;
        if (!session_.file().empty()) {
            file = std::filesystem::absolute(session_.file());
        }
        geom::SceneResult built =
            geom::build_scene(copy.document, evaluator, file, session_.viewed_child_source());
        update.scene = std::move(built.scene);
        update.warnings.insert(update.warnings.end(), built.warnings.begin(),
                               built.warnings.end());
    } catch (const std::exception& error) {
        update.warnings.push_back(std::string("cannot build the scene: ") + error.what());
    }
    return update;
}

}  // namespace ultrasimple::app
