#include "app/cli.hpp"

#include <cstddef>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <optional>
#include <ostream>
#include <sstream>
#include <utility>

#include "app/shell.hpp"
#include "cmd/config.hpp"
#include "cmd/file_child_source.hpp"
#include "cmd/session.hpp"
#include "core/document.hpp"
#include "core/evaluator.hpp"
#include "core/expression_text.hpp"
#include "core/version.hpp"
#include "io/file_util.hpp"
#include "io/json_format.hpp"
#include "io/snapshot.hpp"
#include "io/file_data.hpp"

#ifdef ULTRASIMPLE_WITH_UI
#include "app/session_editor.hpp"
#include "ui/viewer.hpp"
#endif

namespace ultrasimple::app {
namespace {

void print_usage(std::ostream& out) {
    out << "Usage: ultrasimple [--config <file>] <command> [arguments]\n"
           "\n"
           "Commands:\n"
           "  new <file.usm>               Create an empty model (refuses to overwrite a file)\n"
           "  check <file.usm>             Load a model, evaluate it and print a summary\n"
           "  view <file.usm>              Show and edit a model in a window (type commands in it)\n"
           "  edit <file.usm>              Edit a model interactively (type 'help' inside)\n"
           "  run <file.usm> <script>      Apply a script of edit commands; stops at the first error\n"
           "  version                      Print the version\n"
           "  help                         Print this message\n"
           "\n"
           "--config <file> names the settings file used by 'edit', 'run' and 'view'; without it\n"
           "the per-user config file is used if it exists.\n"
           "\n"
           "Exit status: 0 ok, 1 usage or file error, 2 invalid model file,\n"
           "3 model does not evaluate, 4 a script command failed.\n";
}

std::string format_number(double value) {
    std::ostringstream stream;
    stream << std::setprecision(12) << value;
    return stream.str();
}

int command_new(const std::string& path, std::ostream& out, std::ostream& err) {
    if (std::filesystem::exists(path)) {
        err << "error: '" << path << "' already exists; not overwriting\n";
        return kExitUsage;
    }
    try {
        const core::Document document;
        io::write_text_file_atomic(path, io::to_json_text(io::snapshot(document)));
    } catch (const std::exception& error) {
        err << "error: " << error.what() << '\n';
        return kExitUsage;
    }
    out << "Created " << path << '\n';
    return kExitOk;
}

// Reads and loads a model file and prints its load warnings to `out`. On
// failure reports to `err`, sets `status` and returns nothing.
std::optional<io::LoadResult> load_model(const std::string& path, std::ostream& out,
                                         std::ostream& err, int& status) {
    std::string text;
    try {
        text = io::read_text_file(path);
    } catch (const std::exception& error) {
        err << "error: " << error.what() << '\n';
        status = kExitUsage;
        return std::nullopt;
    }

    std::optional<io::LoadResult> loaded;
    try {
        loaded.emplace(io::build_document(io::parse_json_text(text)));
    } catch (const io::FormatError& error) {
        err << "error: " << path << ": " << error.what() << '\n';
        status = kExitInvalidFile;
        return std::nullopt;
    }

    for (const std::string& warning : loaded->warnings) {
        out << "warning: " << warning << '\n';
    }
    return loaded;
}

void report_problems(const core::EvaluationReport& report, std::ostream& err) {
    for (const auto& problem : report.problems) {
        err << "error: " << problem.message << '\n';
    }
}

int command_check(const std::string& path, std::ostream& out, std::ostream& err) {
    int status = kExitOk;
    std::optional<io::LoadResult> loaded = load_model(path, out, err, status);
    if (!loaded.has_value()) {
        return status;
    }
    core::Document& document = loaded->document;

    // Expressions may read from submodels; their files start from this file's folder.
    cmd::FileChildSource children(std::filesystem::absolute(path));
    core::ModelEvaluator evaluator(document, &children);
    const core::EvaluationReport report = evaluator.evaluate();
    if (!report.ok()) {
        report_problems(report, err);
        return kExitEvaluation;
    }

    out << path << ": " << document.coordinate_system_count() << " coordinate system(s), "
        << document.parameter_count() << " parameter(s), " << document.shape_count()
        << " shape(s)\n";

    for (const core::Uuid& id : document.parameter_ids()) {
        const core::Parameter* parameter = document.parameter(id);
        out << "  " << parameter->name() << " = "
            << core::to_display_form(document, parameter->source(), &children).text << "  ->  "
            << format_number(evaluator.parameter_value(id).value()) << '\n';
    }

    for (const core::Uuid& id : document.shape_ids()) {
        const core::Shape* shape = document.shape(id);
        out << "  " << shape->name() << " (" << io::primitive_name(shape->type())
            << ")  dimensions:";
        for (std::size_t i = 0; i < shape->dimensions().size(); ++i) {
            out << (i == 0 ? " " : ", ") << format_number(evaluator.dimension_value(id, i).value());
        }
        out << '\n';
    }
    return kExitOk;
}

// Removes "--config <path>" from `args`. Returns false after reporting if the
// path is missing.
bool extract_config_option(std::vector<std::string>& args, std::optional<std::string>& path,
                           std::ostream& err) {
    for (std::size_t i = 0; i < args.size();) {
        if (args[i] != "--config") {
            ++i;
            continue;
        }
        if (i + 1 >= args.size()) {
            err << "error: --config needs a file name\n";
            return false;
        }
        path = args[i + 1];
        args.erase(args.begin() + static_cast<std::ptrdiff_t>(i),
                   args.begin() + static_cast<std::ptrdiff_t>(i) + 2);
    }
    return true;
}

// An explicit config file must be usable; a problem with the per-user file only
// produces a warning.
std::optional<cmd::Config> load_settings(const std::optional<std::string>& explicit_path,
                                         std::ostream& err) {
    cmd::Config config;
    try {
        if (explicit_path.has_value()) {
            config = cmd::load_config(*explicit_path, true);
        } else {
            const std::filesystem::path path = cmd::default_config_path();
            if (!path.empty()) {
                config = cmd::load_config(path, false);
            }
        }
    } catch (const cmd::ConfigError& error) {
        if (explicit_path.has_value()) {
            err << "error: " << error.what() << '\n';
            return std::nullopt;
        }
        err << "warning: ignoring the config file: " << error.what() << '\n';
        return cmd::Config{};
    }
    for (const std::string& warning : config.warnings) {
        err << "warning: config: " << warning << '\n';
    }
    return config;
}

// Loads and evaluates like 'check', then opens the window on an editing session
// of the same file. A build without the interface reports that after the model
// has been checked.
int command_view(const std::string& path, [[maybe_unused]] const std::optional<std::string>& config_path,
                 std::ostream& out, std::ostream& err) {
    int status = kExitOk;
    std::optional<io::LoadResult> loaded = load_model(path, out, err, status);
    if (!loaded.has_value()) {
        return status;
    }
    core::Document& document = loaded->document;

    cmd::FileChildSource children(std::filesystem::absolute(path));
    core::ModelEvaluator evaluator(document, &children);
    const core::EvaluationReport report = evaluator.evaluate();
    if (!report.ok()) {
        report_problems(report, err);
        return kExitEvaluation;
    }

#ifdef ULTRASIMPLE_WITH_UI
    const std::optional<cmd::Config> config = load_settings(config_path, err);
    if (!config.has_value()) {
        return kExitUsage;
    }
    std::optional<cmd::Session> session;
    try {
        session.emplace(cmd::Session::open(path, config->name_prefixes));
    } catch (const cmd::SessionError& error) {
        err << "error: " << error.what() << '\n';
        return kExitInvalidFile;
    }
    SessionEditor editor(std::move(*session));

    ui::ViewerInfo info;
    info.file = std::filesystem::path(path).filename().string();
    info.title = "UltraSimple - " + info.file;
    info.editor = &editor;

    const ui::ViewerResult result = ui::run_viewer(info);
    if (!result.ok) {
        err << "error: " << result.error << '\n';
        return kExitUsage;
    }
    return kExitOk;
#else
    err << "error: this build has no graphical interface; rebuild with -DULTRASIMPLE_BUILD_UI=ON\n";
    return kExitUsage;
#endif
}

// Opens an existing model for editing; sets `status` and returns nothing on failure.
std::optional<cmd::Session> open_for_editing(const std::string& path, const cmd::Config& config,
                                             std::ostream& out, std::ostream& err, int& status) {
    if (!std::filesystem::exists(path)) {
        err << "error: '" << path << "' does not exist; create it with 'ultrasimple new " << path
            << "'\n";
        status = kExitUsage;
        return std::nullopt;
    }
    try {
        cmd::Session session = cmd::Session::open(path, config.name_prefixes);
        for (const std::string& warning : session.load_warnings()) {
            out << "warning: " << warning << '\n';
        }
        if (!session.load_warnings().empty()) {
            out << "note: entities skipped while loading are lost if you save\n";
        }
        return std::optional<cmd::Session>(std::move(session));
    } catch (const cmd::SessionError& error) {
        err << "error: " << error.what() << '\n';
        status = kExitInvalidFile;
        return std::nullopt;
    }
}

int command_edit(const std::string& path, const cmd::Config& config, std::istream& in,
                 std::ostream& out, std::ostream& err) {
    int status = kExitOk;
    std::optional<cmd::Session> session = open_for_editing(path, config, out, err, status);
    if (!session.has_value()) {
        return status;
    }
    out << "Editing " << path << " (type 'help' for commands, 'quit' to leave)\n";
    return run_edit(*session, in, out, err);
}

int command_run(const std::string& path, const std::string& script_path, const cmd::Config& config,
                std::ostream& out, std::ostream& err) {
    std::ifstream script(script_path);
    if (!script) {
        err << "error: cannot read the script '" << script_path << "'\n";
        return kExitUsage;
    }
    int status = kExitOk;
    std::optional<cmd::Session> session = open_for_editing(path, config, out, err, status);
    if (!session.has_value()) {
        return status;
    }
    return run_script(*session, script, script_path, out, err);
}

}  // namespace

bool has_graphical_interface() noexcept {
#ifdef ULTRASIMPLE_WITH_UI
    return true;
#else
    return false;
#endif
}

int run_cli(const std::vector<std::string>& original_args, std::istream& in, std::ostream& out,
            std::ostream& err) {
    std::vector<std::string> args = original_args;
    std::optional<std::string> config_path;
    if (!extract_config_option(args, config_path, err)) {
        return kExitUsage;
    }

    if (args.empty()) {
        out << "UltraSimple " << version_string() << "\nRun 'ultrasimple help' for usage.\n";
        return kExitOk;
    }

    const std::string& command = args.front();
    if (command == "version" || command == "--version") {
        out << "UltraSimple " << version_string() << '\n';
        return kExitOk;
    }
    if (command == "help" || command == "--help" || command == "-h") {
        print_usage(out);
        return kExitOk;
    }
    if (command == "new" || command == "check" || command == "view") {
        if (args.size() != 2) {
            err << "error: '" << command << "' takes exactly one file argument\n";
            print_usage(err);
            return kExitUsage;
        }
        if (command == "new") {
            return command_new(args[1], out, err);
        }
        if (command == "check") {
            return command_check(args[1], out, err);
        }
        return command_view(args[1], config_path, out, err);
    }
    if (command == "edit" || command == "run") {
        const bool editing = command == "edit";
        if (args.size() != (editing ? 2U : 3U)) {
            err << "error: " << (editing ? "'edit' takes exactly one model file"
                                         : "'run' takes a model file and a script file")
                << '\n';
            print_usage(err);
            return kExitUsage;
        }
        const std::optional<cmd::Config> config = load_settings(config_path, err);
        if (!config.has_value()) {
            return kExitUsage;
        }
        return editing ? command_edit(args[1], *config, in, out, err)
                       : command_run(args[1], args[2], *config, out, err);
    }

    err << "error: unknown command '" << command << "'\n";
    print_usage(err);
    return kExitUsage;
}

int run_cli(const std::vector<std::string>& args, std::ostream& out, std::ostream& err) {
    return run_cli(args, std::cin, out, err);
}

}  // namespace ultrasimple::app
