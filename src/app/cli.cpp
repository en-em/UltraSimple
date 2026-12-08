#include "app/cli.hpp"

#include <filesystem>
#include <iomanip>
#include <optional>
#include <ostream>
#include <sstream>

#include "core/document.hpp"
#include "core/evaluator.hpp"
#include "core/expression_text.hpp"
#include "core/version.hpp"
#include "io/file_util.hpp"
#include "io/json_format.hpp"
#include "io/snapshot.hpp"
#include "io/file_data.hpp"

namespace ultrasimple::app {
namespace {

void print_usage(std::ostream& out) {
    out << "Usage: ultrasimple <command> [arguments]\n"
           "\n"
           "Commands:\n"
           "  new <file.usm>     Create an empty model (refuses to overwrite a file)\n"
           "  check <file.usm>   Load a model, evaluate it and print a summary\n"
           "  version            Print the version\n"
           "  help               Print this message\n"
           "\n"
           "Exit status: 0 ok, 1 usage or file error, 2 invalid model file,\n"
           "3 model does not evaluate.\n";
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

int command_check(const std::string& path, std::ostream& out, std::ostream& err) {
    std::string text;
    try {
        text = io::read_text_file(path);
    } catch (const std::exception& error) {
        err << "error: " << error.what() << '\n';
        return kExitUsage;
    }

    std::optional<io::LoadResult> loaded;
    try {
        loaded.emplace(io::build_document(io::parse_json_text(text)));
    } catch (const io::FormatError& error) {
        err << "error: " << path << ": " << error.what() << '\n';
        return kExitInvalidFile;
    }
    core::Document& document = loaded->document;

    for (const std::string& warning : loaded->warnings) {
        out << "warning: " << warning << '\n';
    }

    core::ModelEvaluator evaluator(document);
    const core::EvaluationReport report = evaluator.evaluate();
    if (!report.ok()) {
        for (const auto& problem : report.problems) {
            err << "error: " << problem.message << '\n';
        }
        return kExitEvaluation;
    }

    out << path << ": " << document.coordinate_system_count() << " coordinate system(s), "
        << document.parameter_count() << " parameter(s), " << document.shape_count()
        << " shape(s)\n";

    for (const core::Uuid& id : document.parameter_ids()) {
        const core::Parameter* parameter = document.parameter(id);
        out << "  " << parameter->name() << " = "
            << core::to_display_form(document, parameter->source()).text << "  ->  "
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

}  // namespace

int run_cli(const std::vector<std::string>& args, std::ostream& out, std::ostream& err) {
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
    if (command == "new" || command == "check") {
        if (args.size() != 2) {
            err << "error: '" << command << "' takes exactly one file argument\n";
            print_usage(err);
            return kExitUsage;
        }
        return command == "new" ? command_new(args[1], out, err)
                                : command_check(args[1], out, err);
    }

    err << "error: unknown command '" << command << "'\n";
    print_usage(err);
    return kExitUsage;
}

}  // namespace ultrasimple::app
