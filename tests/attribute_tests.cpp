#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <variant>

#include "cmd/attribute_text.hpp"
#include "cmd/command_parser.hpp"
#include "cmd/session.hpp"
#include "test_framework.hpp"

using namespace ultrasimple;
using cmd::Outcome;
using cmd::Session;

namespace {

Session make_session() { return Session(core::Document(), std::filesystem::path()); }

Outcome ok(Session& session, const std::string& line) {
    Outcome outcome = session.execute_line(line);
    if (!outcome.ok) {
        test::report_failure(__FILE__, __LINE__, "'" + line + "' failed: " + outcome.message);
    }
    return outcome;
}

Outcome bad(Session& session, const std::string& line) {
    Outcome outcome = session.execute_line(line);
    if (outcome.ok) {
        test::report_failure(__FILE__, __LINE__, "'" + line + "' should have failed");
    }
    return outcome;
}

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

const core::Shape* shape_named(const Session& session, const std::string& name) {
    const auto id = session.document().resolve(name);
    return id.has_value() ? session.document().shape(*id) : nullptr;
}

std::size_t attribute_count(const Session& session, const std::string& name) {
    const core::Shape* shape = shape_named(session, name);
    return shape != nullptr ? shape->attributes().size() : 0;
}

std::string attribute(const Session& session, const std::string& name, const std::string& key) {
    const core::Shape* shape = shape_named(session, name);
    if (shape == nullptr || shape->attributes().count(key) == 0) {
        return "<missing>";
    }
    return shape->attributes().at(key);
}

std::optional<cmd::AttrCommand> parsed_attr(const std::string& line) {
    const cmd::ParseOutcome outcome = cmd::parse_line(line);
    if (!outcome.ok() || !outcome.command.has_value()) {
        return std::nullopt;
    }
    if (const auto* attr = std::get_if<cmd::AttrCommand>(&*outcome.command)) {
        return *attr;
    }
    return std::nullopt;
}

std::string parse_error(const std::string& line) { return cmd::parse_line(line).error; }

std::string read_all(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream text;
    text << in.rdbuf();
    return text.str();
}

}  // namespace

// ---- parsing ----

TEST(attr_parses_a_plain_value) {
    const auto command = parsed_attr("attr b mass = 12.5");
    CHECK(command.has_value());
    if (command.has_value()) {
        CHECK(command->shape == "b");
        CHECK(command->key == "mass");
        CHECK(command->value == "12.5");
    }
}

TEST(attr_value_is_the_rest_of_the_line) {
    const auto spaced = parsed_attr("attr b note =   two  words  ");
    CHECK(spaced.has_value() && spaced->value == "two  words");
    const auto slashes = parsed_attr("attr b url = http://example.com//x");
    CHECK(slashes.has_value() && slashes->value == "http://example.com//x");
    const auto equals = parsed_attr("attr b formula = a = b");
    CHECK(equals.has_value() && equals->value == "a = b");
    const auto tight = parsed_attr("attr b mass=3");
    CHECK(tight.has_value() && tight->key == "mass" && tight->value == "3");
}

TEST(attr_quotes_keep_spaces_and_support_escapes) {
    const auto padded = parsed_attr("attr b note = \"  padded  \"");
    CHECK(padded.has_value() && padded->value == "  padded  ");
    const auto escaped = parsed_attr("attr b q = \"say \\\"hi\\\" \\\\ ok\"");
    CHECK(escaped.has_value() && escaped->value == "say \"hi\" \\ ok");
    const auto empty = parsed_attr("attr b e = \"\"");
    CHECK(empty.has_value() && empty->value.empty());
    const auto inner = parsed_attr("attr b p = a\"b");
    CHECK(inner.has_value() && inner->value == "a\"b");
}

TEST(attr_rejects_malformed_lines) {
    for (const char* line :
         {"attr", "attr b", "attr b mass", "attr b mass 5", "attr b mass =", "attr b = 5",
          "attr b mass = \"open", "attr b mass = \"x\" y", "attr b mass = \"a\\n\"",
          "attr 1b mass = 5"}) {
        const std::string error = parse_error(line);
        CHECK(!error.empty());
        CHECK(contains(error, "attr:"));
    }
}

TEST(unattr_parses_and_rejects_malformed_lines) {
    const cmd::ParseOutcome good = cmd::parse_line("unattr b mass");
    CHECK(good.ok());
    CHECK(good.command.has_value());
    if (good.command.has_value()) {
        const auto* command = std::get_if<cmd::UnattrCommand>(&*good.command);
        CHECK(command != nullptr);
        if (command != nullptr) {
            CHECK(command->shape == "b");
            CHECK(command->key == "mass");
        }
    }
    for (const char* line : {"unattr", "unattr b", "unattr b k extra", "unattr b k=1", "unattr 1b k"}) {
        const std::string error = parse_error(line);
        CHECK(!error.empty());
        CHECK(contains(error, "unattr:"));
    }
}

TEST(attribute_values_survive_formatting_and_parsing) {
    for (const std::string value : {"", " a", "a ", "  ", "plain", "two words", "\"q\"", "a\\b",
                                    "say \"hi\"", "a = b", "\"", "x\"", "//not a comment"}) {
        const auto command = parsed_attr("attr b k = " + cmd::format_attribute_value(value));
        CHECK(command.has_value());
        if (command.has_value()) {
            CHECK(command->value == value);
        }
    }
}

// ---- editing ----

TEST(session_attr_adds_and_replaces) {
    Session session = make_session();
    ok(session, "box b");
    ok(session, "attr b mass = 12.5");
    ok(session, "attr b part = base");
    CHECK(attribute_count(session, "b") == 2);
    CHECK(attribute(session, "b", "mass") == "12.5");
    ok(session, "attr b mass = 13");
    CHECK(attribute_count(session, "b") == 2);
    CHECK(attribute(session, "b", "mass") == "13");
    CHECK(attribute(session, "b", "part") == "base");
}

TEST(session_attribute_values_are_text_never_expressions) {
    Session session = make_session();
    ok(session, "param w = 2");
    ok(session, "box b size=(w, 1, 1)");
    ok(session, "attr b formula = w * 2 + nothing");
    CHECK(attribute(session, "b", "formula") == "w * 2 + nothing");
    ok(session, "rename w width");
    CHECK(attribute(session, "b", "formula") == "w * 2 + nothing");
}

TEST(session_only_shapes_carry_attributes) {
    Session session = make_session();
    ok(session, "param w = 1");
    ok(session, "cs c");
    ok(session, "box b");
    for (const char* line : {"attr w k = 1", "attr c k = 1", "attr origin k = 1",
                             "attr nothing k = 1", "unattr w k", "unattr c k"}) {
        bad(session, line);
    }
    const Outcome outcome = bad(session, "attr w k = 1");
    CHECK(contains(outcome.message, "not a shape"));
    CHECK(attribute_count(session, "b") == 0);
}

TEST(session_unattr_removes_and_refuses_a_missing_key) {
    Session session = make_session();
    ok(session, "box b");
    ok(session, "attr b a = 1");
    ok(session, "attr b c = 2");
    ok(session, "unattr b a");
    CHECK(attribute_count(session, "b") == 1);
    CHECK(attribute(session, "b", "a") == "<missing>");
    const Outcome outcome = bad(session, "unattr b a");
    CHECK(contains(outcome.message, "no attribute"));
    CHECK(attribute(session, "b", "c") == "2");
}

TEST(session_attributes_are_per_shape) {
    Session session = make_session();
    ok(session, "box a");
    ok(session, "box b");
    ok(session, "attr a k = one");
    ok(session, "attr b k = two");
    CHECK(attribute(session, "a", "k") == "one");
    CHECK(attribute(session, "b", "k") == "two");
}

TEST(session_attribute_changes_can_be_undone_and_redone) {
    Session session = make_session();
    ok(session, "box b");
    ok(session, "attr b k = v");
    CHECK(session.dirty());
    ok(session, "undo");
    CHECK(attribute_count(session, "b") == 0);
    ok(session, "redo");
    CHECK(attribute(session, "b", "k") == "v");
    ok(session, "unattr b k");
    CHECK(attribute_count(session, "b") == 0);
    ok(session, "undo");
    CHECK(attribute(session, "b", "k") == "v");
}

TEST(session_a_failed_attribute_command_changes_nothing) {
    Session session = make_session();
    ok(session, "box b");
    ok(session, "attr b k = v");
    bad(session, "attr nothing k = x");
    bad(session, "unattr b missing");
    CHECK(attribute_count(session, "b") == 1);
    ok(session, "undo");
    CHECK(attribute_count(session, "b") == 0);
    CHECK(shape_named(session, "b") != nullptr);
}

TEST(session_attributes_survive_rename_and_move) {
    Session session = make_session();
    ok(session, "cs up");
    ok(session, "box b");
    ok(session, "attr b k = v");
    ok(session, "rename b c");
    ok(session, "move c to up");
    CHECK(attribute(session, "c", "k") == "v");
}

TEST(session_list_shows_attributes_under_their_shape) {
    Session session = make_session();
    ok(session, "box b");
    ok(session, "attr b mass = 12.5");
    ok(session, "attr b note = \"  padded  \"");
    ok(session, "attr b empty = \"\"");
    const Outcome outcome = ok(session, "list");
    CHECK(contains(outcome.message, "mass = 12.5"));
    CHECK(contains(outcome.message, "note = \"  padded  \""));
    CHECK(contains(outcome.message, "empty = \"\""));
    CHECK(contains(ok(session, "help").message, "attr shape key = value"));
}

// ---- files ----

TEST(session_attributes_save_and_load_as_text) {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "ultrasimple_attribute_round_trip.usm";
    std::filesystem::remove(path);
    {
        Session session(core::Document(), path);
        ok(session, "box b");
        ok(session, "attr b plain = hello world");
        ok(session, "attr b number = 12.5");
        ok(session, "attr b quoted = \"say \\\"hi\\\" \\\\ ok\"");
        ok(session, "attr b empty = \"\"");
        ok(session, "save");
        CHECK(!session.dirty());
    }
    const std::string text = read_all(path);
    CHECK(contains(text, "\"number\": \"12.5\""));

    Session loaded = Session::open(path);
    CHECK(loaded.load_warnings().empty());
    CHECK(!loaded.dirty());
    CHECK(attribute_count(loaded, "b") == 4);
    CHECK(attribute(loaded, "b", "plain") == "hello world");
    CHECK(attribute(loaded, "b", "number") == "12.5");
    CHECK(attribute(loaded, "b", "quoted") == "say \"hi\" \\ ok");
    CHECK(attribute(loaded, "b", "empty").empty());
    std::filesystem::remove(path);
}

TEST(session_open_converts_numeric_attributes_with_a_warning) {
    const std::string origin = std::string(30, 'd') + "01";
    const std::string shape = std::string(30, 'd') + "02";
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "ultrasimple_attribute_numbers.usm";
    {
        std::ofstream out(path, std::ios::binary);
        out << R"({"format_version": 1,
  "coordinate_systems": [{"id": ")" << origin << R"(", "name": "origin"}],
  "shapes": [{"id": ")" << shape << R"(", "name": "b", "type": "box",
    "coordinate_system": ")" << origin << R"(", "dimensions": ["1", "1", "1"],
    "attributes": {"mass": 12.5, "part": "base"}}]})";
    }
    Session session = Session::open(path);
    CHECK(session.load_warnings().size() == 1);
    if (!session.load_warnings().empty()) {
        CHECK(contains(session.load_warnings().front(), "attribute 'mass' was a number"));
    }
    CHECK(attribute(session, "b", "mass") == "12.5");
    CHECK(attribute(session, "b", "part") == "base");

    ok(session, "save");
    CHECK(contains(read_all(path), "\"mass\": \"12.5\""));
    Session reloaded = Session::open(path);
    CHECK(reloaded.load_warnings().empty());
    std::filesystem::remove(path);
}
