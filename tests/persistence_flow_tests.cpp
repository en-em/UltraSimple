#include <filesystem>
#include <sstream>
#include <string>
#include <vector>

#include "app/cli.hpp"
#include "core/document.hpp"
#include "core/expression_text.hpp"
#include "io/file_util.hpp"
#include "io/json_format.hpp"
#include "io/snapshot.hpp"
#include "test_framework.hpp"

using namespace ultrasimple::app;
using ultrasimple::core::Document;
using ultrasimple::core::PrimitiveType;
using ultrasimple::core::Uuid;
namespace io = ultrasimple::io;

namespace {

struct Run {
    int status;
    std::string out;
    std::string err;
};

Run run(const std::vector<std::string>& args) {
    std::ostringstream out;
    std::ostringstream err;
    const int status = run_cli(args, out, err);
    return {status, out.str(), err.str()};
}

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

std::filesystem::path scratch(const std::string& name) {
    const auto directory = std::filesystem::temp_directory_path() / ("ultrasimple_flow_" + name);
    std::filesystem::remove_all(directory);
    std::filesystem::create_directories(directory);
    return directory;
}

const std::string kOrigin = "cccccccccccccccccccccccccccccc01";
const std::string kW = "cccccccccccccccccccccccccccccc02";
const std::string kH = "cccccccccccccccccccccccccccccc03";

std::string model_text(const std::string& h_expr) {
    return R"({"format_version": 1,
  "coordinate_systems": [{"id": ")" + kOrigin + R"(", "name": "origin"}],
  "parameters": [
    {"id": ")" + kW + R"(", "name": "w", "expr": "2.5"},
    {"id": ")" + kH + R"(", "name": "h", "expr": ")" + h_expr + R"("}
  ]})";
}

}  // namespace

TEST(saved_text_uses_identity_references_not_names) {
    Document document;
    const Uuid w = document.add_parameter("w", "2");
    document.add_parameter("h", "w * 3");
    const std::string text = io::to_json_text(io::snapshot(document));
    CHECK(contains(text, "@" + w.str() + " * 3"));
    CHECK(!contains(text, "\"w * 3\""));
}

TEST(a_renamed_entity_does_not_change_the_saved_expression) {
    Document document;
    const Uuid w = document.add_parameter("w", "2");
    const Uuid h = document.add_parameter("h", "w * 3");
    document.parameter(h)->set_source(
        ultrasimple::core::to_identity_form(document, "w * 3").text);
    const std::string before = io::to_json_text(io::snapshot(document));
    document.rename_entity(w, "width");
    const std::string after = io::to_json_text(io::snapshot(document));
    CHECK(contains(after, "\"name\": \"width\""));
    CHECK(contains(after, "@" + w.str() + " * 3"));
    CHECK(contains(before, "@" + w.str() + " * 3"));
}

TEST(new_creates_a_model_that_check_accepts) {
    const auto directory = scratch("new_check");
    const std::string path = (directory / "model.usm").string();

    const Run created = run({"new", path});
    CHECK(created.status == kExitOk);
    CHECK(contains(created.out, "Created"));
    CHECK(std::filesystem::exists(path));

    const Run checked = run({"check", path});
    CHECK(checked.status == kExitOk);
    CHECK(contains(checked.out, "1 coordinate system(s)"));
    CHECK(contains(checked.out, "0 parameter(s)"));
    std::filesystem::remove_all(directory);
}

TEST(new_refuses_to_overwrite_an_existing_file) {
    const auto directory = scratch("no_overwrite");
    const std::string path = (directory / "model.usm").string();
    CHECK(run({"new", path}).status == kExitOk);
    const std::string before = io::read_text_file(path);

    const Run again = run({"new", path});
    CHECK(again.status == kExitUsage);
    CHECK(contains(again.err, "already exists"));
    CHECK(io::read_text_file(path) == before);
    std::filesystem::remove_all(directory);
}

TEST(new_into_a_missing_directory_is_a_usage_error) {
    const auto directory = scratch("missing_dir");
    const Run result = run({"new", (directory / "nope" / "model.usm").string()});
    CHECK(result.status == kExitUsage);
    CHECK(contains(result.err, "error:"));
    std::filesystem::remove_all(directory);
}

TEST(check_shows_expressions_with_names_and_values) {
    const auto directory = scratch("display");
    const std::string path = (directory / "model.usm").string();
    io::write_text_file_atomic(path, model_text("@" + kW + " * 2"));

    const Run result = run({"check", path});
    CHECK(result.status == kExitOk);
    CHECK(contains(result.out, "2 parameter(s)"));
    CHECK(contains(result.out, "w = 2.5  ->  2.5"));
    CHECK(contains(result.out, "h = w * 2  ->  5"));
    std::filesystem::remove_all(directory);
}

TEST(check_rejects_text_that_is_not_json) {
    const auto directory = scratch("garbage");
    const std::string path = (directory / "model.usm").string();
    io::write_text_file_atomic(path, "{ not json");
    const Run result = run({"check", path});
    CHECK(result.status == kExitInvalidFile);
    CHECK(contains(result.err, path));
    std::filesystem::remove_all(directory);
}

TEST(check_rejects_a_newer_format_version) {
    const auto directory = scratch("newer");
    const std::string path = (directory / "model.usm").string();
    io::write_text_file_atomic(path, R"({"format_version": 99})");
    const Run result = run({"check", path});
    CHECK(result.status == kExitInvalidFile);
    CHECK(contains(result.err, "format_version"));
    std::filesystem::remove_all(directory);
}

TEST(check_reports_a_model_that_does_not_evaluate) {
    const auto directory = scratch("eval_error");
    const std::string path = (directory / "model.usm").string();
    io::write_text_file_atomic(path, model_text("1 / 0"));
    const Run result = run({"check", path});
    CHECK(result.status == kExitEvaluation);
    CHECK(contains(result.err, "division by zero"));
    CHECK(contains(result.err, "parameter 'h'"));
    std::filesystem::remove_all(directory);
}

TEST(check_prints_load_warnings_but_still_succeeds) {
    const auto directory = scratch("warnings");
    const std::string path = (directory / "model.usm").string();
    const std::string text = R"({"format_version": 1,
  "coordinate_systems": [{"id": ")" + kOrigin + R"(", "name": "origin"}],
  "parameters": [
    {"id": ")" + kW + R"(", "name": "w", "expr": "1"},
    {"id": ")" + kW + R"(", "name": "duplicate_id", "expr": "2"}
  ]})";
    io::write_text_file_atomic(path, text);
    const Run result = run({"check", path});
    CHECK(result.status == kExitOk);
    CHECK(contains(result.out, "warning: parameters[1] 'duplicate_id'"));
    CHECK(contains(result.out, "1 parameter(s)"));
    std::filesystem::remove_all(directory);
}

TEST(a_name_based_file_still_loads_and_evaluates) {
    const auto directory = scratch("legacy_names");
    const std::string path = (directory / "model.usm").string();
    io::write_text_file_atomic(path, model_text("w * 2"));
    const Run result = run({"check", path});
    CHECK(result.status == kExitOk);
    CHECK(contains(result.out, "h = w * 2  ->  5"));
    std::filesystem::remove_all(directory);
}
