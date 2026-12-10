#include <filesystem>
#include <fstream>
#include <map>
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

std::size_t model_count(const Session& session) { return session.document().attributes().size(); }

std::string model_attribute(const Session& session, const std::string& key) {
    const auto& attributes = session.document().attributes();
    return attributes.count(key) == 0 ? std::string("<missing>") : attributes.at(key);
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

std::optional<cmd::UnattrCommand> parsed_unattr(const std::string& line) {
    const cmd::ParseOutcome outcome = cmd::parse_line(line);
    if (!outcome.ok() || !outcome.command.has_value()) {
        return std::nullopt;
    }
    if (const auto* unattr = std::get_if<cmd::UnattrCommand>(&*outcome.command)) {
        return *unattr;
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

void write_all(const std::filesystem::path& path, const std::string& text) {
    std::ofstream out(path, std::ios::binary);
    out << text;
}

const std::string kOrigin = std::string(30, 'd') + "01";
const std::string kShape = std::string(30, 'd') + "02";

// A minimal file with one box named b; `model` and `shape` are the bodies of
// the two attributes objects.
std::string file_with(const std::string& model, const std::string& shape) {
    return "{\"format_version\": 1, \"attributes\": {" + model +
           "}, \"coordinate_systems\": [{\"id\": \"" + kOrigin +
           "\", \"name\": \"origin\"}], \"shapes\": [{\"id\": \"" + kShape +
           "\", \"name\": \"b\", \"type\": \"box\", \"coordinate_system\": \"" + kOrigin +
           "\", \"dimensions\": [\"1\", \"1\", \"1\"], \"attributes\": {" + shape + "}}]}";
}

}  // namespace

// ---- parsing ----

TEST(attr_parses_a_model_attribute) {
    const auto command = parsed_attr("attr version = 1.2");
    CHECK(command.has_value());
    if (command.has_value()) {
        CHECK(!command->shape.has_value());
        CHECK(command->key == "version");
        CHECK(command->value == "1.2");
    }
}

TEST(attr_parses_a_shape_attribute) {
    const auto command = parsed_attr("attr b.mass = 12.5");
    CHECK(command.has_value());
    if (command.has_value()) {
        CHECK(command->shape.has_value() && *command->shape == "b");
        CHECK(command->key == "mass");
        CHECK(command->value == "12.5");
    }
}

TEST(attr_shape_is_the_part_before_the_first_dot) {
    const auto command = parsed_attr("attr b.part.number = 7");
    CHECK(command.has_value());
    if (command.has_value()) {
        CHECK(command->shape.has_value() && *command->shape == "b");
        CHECK(command->key == "part.number");
    }
}

TEST(attr_value_is_the_rest_of_the_line) {
    const auto spaced = parsed_attr("attr note =   two  words  ");
    CHECK(spaced.has_value() && spaced->value == "two  words");
    const auto slashes = parsed_attr("attr b.url = http://example.com//x");
    CHECK(slashes.has_value() && slashes->value == "http://example.com//x");
    const auto equals = parsed_attr("attr formula = a = b");
    CHECK(equals.has_value() && equals->value == "a = b");
    const auto tight = parsed_attr("attr b.mass=3");
    CHECK(tight.has_value() && tight->key == "mass" && tight->value == "3");
}

TEST(attr_quotes_keep_spaces_and_support_escapes) {
    const auto padded = parsed_attr("attr b.note = \"  padded  \"");
    CHECK(padded.has_value() && padded->value == "  padded  ");
    const auto escaped = parsed_attr("attr q = \"say \\\"hi\\\" \\\\ ok\"");
    CHECK(escaped.has_value() && escaped->value == "say \"hi\" \\ ok");
    const auto empty = parsed_attr("attr e = \"\"");
    CHECK(empty.has_value() && empty->value.empty());
    const auto inner = parsed_attr("attr p = a\"b");
    CHECK(inner.has_value() && inner->value == "a\"b");
}

TEST(attr_rejects_malformed_lines) {
    for (const char* line :
         {"attr", "attr b", "attr b.mass", "attr mass =", "attr = 5", "attr b.mass =",
          "attr mass = \"open", "attr mass = \"x\" y", "attr mass = \"a\\n\"",
          "attr 1b.mass = 5", "attr b. = 5", "attr .k = 5"}) {
        const std::string error = parse_error(line);
        CHECK(!error.empty());
        CHECK(contains(error, "attr:"));
    }
}

TEST(attr_the_old_two_word_form_is_rejected_with_a_hint) {
    const std::string error = parse_error("attr b mass = 5");
    CHECK(contains(error, "attr:"));
    CHECK(contains(error, "shape.key"));
    CHECK(contains(error, "b.key"));
}

TEST(unattr_parses_model_and_shape_targets) {
    const auto model = parsed_unattr("unattr version");
    CHECK(model.has_value());
    if (model.has_value()) {
        CHECK(!model->shape.has_value());
        CHECK(model->key == "version");
    }
    const auto shape = parsed_unattr("unattr b.mass");
    CHECK(shape.has_value());
    if (shape.has_value()) {
        CHECK(shape->shape.has_value() && *shape->shape == "b");
        CHECK(shape->key == "mass");
    }
}

TEST(unattr_rejects_malformed_lines) {
    for (const char* line : {"unattr", "unattr b mass", "unattr b.k extra", "unattr b.k=1",
                             "unattr 1b.k", "unattr b."}) {
        const std::string error = parse_error(line);
        CHECK(!error.empty());
        CHECK(contains(error, "unattr:"));
    }
}

TEST(attribute_values_survive_formatting_and_parsing) {
    for (const std::string value : {"", " a", "a ", "  ", "plain", "two words", "\"q\"", "a\\b",
                                    "say \"hi\"", "a = b", "\"", "x\"", "//not a comment"}) {
        const std::string text = cmd::format_attribute_value(value);
        const auto shape = parsed_attr("attr b.k = " + text);
        CHECK(shape.has_value() && shape->value == value);
        const auto model = parsed_attr("attr k = " + text);
        CHECK(model.has_value() && model->value == value);
    }
}

// ---- editing shapes ----

TEST(session_attr_adds_and_replaces_a_shape_attribute) {
    Session session = make_session();
    ok(session, "box b");
    ok(session, "attr b.mass = 12.5");
    ok(session, "attr b.part = base");
    CHECK(attribute_count(session, "b") == 2);
    CHECK(attribute(session, "b", "mass") == "12.5");
    ok(session, "attr b.mass = 13");
    CHECK(attribute_count(session, "b") == 2);
    CHECK(attribute(session, "b", "mass") == "13");
    CHECK(attribute(session, "b", "part") == "base");
    CHECK(model_count(session) == 0);
}

TEST(session_attribute_values_are_text_never_expressions) {
    Session session = make_session();
    ok(session, "param w = 2");
    ok(session, "box b size=(w, 1, 1)");
    ok(session, "attr b.formula = w * 2 + nothing");
    ok(session, "attr formula = w * 3 + nothing");
    ok(session, "rename w width");
    CHECK(attribute(session, "b", "formula") == "w * 2 + nothing");
    CHECK(model_attribute(session, "formula") == "w * 3 + nothing");
}

TEST(session_only_shapes_and_the_model_carry_attributes) {
    Session session = make_session();
    ok(session, "param w = 1");
    ok(session, "cs c");
    ok(session, "box b");
    for (const char* line : {"attr w.k = 1", "attr c.k = 1", "attr origin.k = 1",
                             "attr nothing.k = 1", "unattr w.k", "unattr c.k"}) {
        bad(session, line);
    }
    const Outcome outcome = bad(session, "attr w.k = 1");
    CHECK(contains(outcome.message, "not a shape"));
    CHECK(attribute_count(session, "b") == 0);
    CHECK(model_count(session) == 0);
}

TEST(session_unattr_removes_a_shape_attribute_and_refuses_a_missing_key) {
    Session session = make_session();
    ok(session, "box b");
    ok(session, "attr b.a = 1");
    ok(session, "attr b.c = 2");
    ok(session, "unattr b.a");
    CHECK(attribute_count(session, "b") == 1);
    CHECK(attribute(session, "b", "a") == "<missing>");
    const Outcome outcome = bad(session, "unattr b.a");
    CHECK(contains(outcome.message, "no attribute"));
    CHECK(attribute(session, "b", "c") == "2");
}

TEST(session_attributes_are_per_shape) {
    Session session = make_session();
    ok(session, "box a");
    ok(session, "box b");
    ok(session, "attr a.k = one");
    ok(session, "attr b.k = two");
    CHECK(attribute(session, "a", "k") == "one");
    CHECK(attribute(session, "b", "k") == "two");
}

TEST(session_a_shape_key_may_contain_dots) {
    Session session = make_session();
    ok(session, "box b");
    ok(session, "attr b.part.number = 7");
    CHECK(attribute(session, "b", "part.number") == "7");
    ok(session, "unattr b.part.number");
    CHECK(attribute_count(session, "b") == 0);
}

// ---- editing the model ----

TEST(session_attr_adds_and_replaces_a_model_attribute) {
    Session session = make_session();
    ok(session, "attr version = 1.2");
    ok(session, "attr author = Ada Lovelace");
    CHECK(model_count(session) == 2);
    CHECK(model_attribute(session, "version") == "1.2");
    ok(session, "attr version = 2");
    CHECK(model_count(session) == 2);
    CHECK(model_attribute(session, "version") == "2");
    CHECK(model_attribute(session, "author") == "Ada Lovelace");
}

TEST(session_unattr_removes_a_model_attribute_and_refuses_a_missing_key) {
    Session session = make_session();
    ok(session, "attr a = 1");
    ok(session, "attr c = 2");
    ok(session, "unattr a");
    CHECK(model_count(session) == 1);
    CHECK(model_attribute(session, "a") == "<missing>");
    const Outcome outcome = bad(session, "unattr a");
    CHECK(contains(outcome.message, "the model has no attribute"));
    CHECK(model_attribute(session, "c") == "2");
}

TEST(session_model_and_shape_attributes_with_the_same_key_are_separate) {
    Session session = make_session();
    ok(session, "box b");
    ok(session, "attr mass = model");
    ok(session, "attr b.mass = shape");
    CHECK(model_attribute(session, "mass") == "model");
    CHECK(attribute(session, "b", "mass") == "shape");
    ok(session, "unattr mass");
    CHECK(attribute(session, "b", "mass") == "shape");
    CHECK(model_count(session) == 0);
}

TEST(session_a_model_attribute_may_share_a_name_with_an_entity) {
    Session session = make_session();
    ok(session, "box b");
    ok(session, "attr b = just a label");
    CHECK(model_attribute(session, "b") == "just a label");
    CHECK(attribute_count(session, "b") == 0);
}

// ---- history ----

TEST(session_attribute_changes_can_be_undone_and_redone) {
    Session session = make_session();
    ok(session, "box b");
    ok(session, "attr b.k = v");
    ok(session, "attr title = T");
    CHECK(session.dirty());
    ok(session, "undo");
    CHECK(model_count(session) == 0);
    CHECK(attribute(session, "b", "k") == "v");
    ok(session, "undo");
    CHECK(attribute_count(session, "b") == 0);
    ok(session, "redo");
    ok(session, "redo");
    CHECK(attribute(session, "b", "k") == "v");
    CHECK(model_attribute(session, "title") == "T");
    ok(session, "unattr title");
    CHECK(model_count(session) == 0);
    ok(session, "undo");
    CHECK(model_attribute(session, "title") == "T");
}

TEST(session_a_failed_attribute_command_changes_nothing) {
    Session session = make_session();
    ok(session, "box b");
    ok(session, "attr b.k = v");
    ok(session, "attr title = T");
    bad(session, "attr nothing.k = x");
    bad(session, "unattr b.missing");
    bad(session, "unattr missing");
    CHECK(attribute_count(session, "b") == 1);
    CHECK(model_count(session) == 1);
    ok(session, "undo");
    CHECK(model_count(session) == 0);
    CHECK(attribute_count(session, "b") == 1);
}

TEST(session_attributes_survive_rename_and_move) {
    Session session = make_session();
    ok(session, "cs up");
    ok(session, "box b");
    ok(session, "attr b.k = v");
    ok(session, "attr title = T");
    ok(session, "rename b c");
    ok(session, "move c to up");
    CHECK(attribute(session, "c", "k") == "v");
    CHECK(model_attribute(session, "title") == "T");
}

// ---- list ----

TEST(session_list_shows_attributes) {
    Session session = make_session();
    ok(session, "box b");
    ok(session, "attr b.mass = 12.5");
    ok(session, "attr b.note = \"  padded  \"");
    ok(session, "attr b.empty = \"\"");
    ok(session, "attr version = 1.2");
    const Outcome outcome = ok(session, "list");
    CHECK(contains(outcome.message, "mass = 12.5"));
    CHECK(contains(outcome.message, "note = \"  padded  \""));
    CHECK(contains(outcome.message, "empty = \"\""));
    CHECK(contains(outcome.message, "Attributes:\n  version = 1.2"));
    CHECK(contains(ok(session, "help").message, "attr [shape.]key = value"));
}

TEST(session_list_has_no_attributes_section_when_the_model_has_none) {
    Session session = make_session();
    ok(session, "box b");
    ok(session, "attr b.mass = 12.5");
    CHECK(!contains(ok(session, "list").message, "Attributes:"));
}

// ---- files ----

TEST(session_attributes_save_and_load_as_text) {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "ultrasimple_attribute_round_trip.usm";
    std::filesystem::remove(path);
    {
        Session session(core::Document(), path);
        ok(session, "box b");
        ok(session, "attr b.plain = hello world");
        ok(session, "attr b.number = 12.5");
        ok(session, "attr b.quoted = \"say \\\"hi\\\" \\\\ ok\"");
        ok(session, "attr b.empty = \"\"");
        ok(session, "attr version = 1.2");
        ok(session, "attr note = \"  padded  \"");
        ok(session, "save");
        CHECK(!session.dirty());
    }
    const std::string text = read_all(path);
    CHECK(contains(text, "\"number\": \"12.5\""));
    CHECK(contains(text, "\"version\": \"1.2\""));

    Session loaded = Session::open(path);
    CHECK(loaded.load_warnings().empty());
    CHECK(!loaded.dirty());
    CHECK(attribute_count(loaded, "b") == 4);
    CHECK(attribute(loaded, "b", "plain") == "hello world");
    CHECK(attribute(loaded, "b", "number") == "12.5");
    CHECK(attribute(loaded, "b", "quoted") == "say \"hi\" \\ ok");
    CHECK(attribute(loaded, "b", "empty").empty());
    CHECK(model_count(loaded) == 2);
    CHECK(model_attribute(loaded, "version") == "1.2");
    CHECK(model_attribute(loaded, "note") == "  padded  ");
    std::filesystem::remove(path);
}

TEST(session_a_file_without_model_attributes_loads_with_none) {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "ultrasimple_attribute_none.usm";
    write_all(path, "{\"format_version\": 1, \"coordinate_systems\": [{\"id\": \"" + kOrigin +
                        "\", \"name\": \"origin\"}]}");
    Session session = Session::open(path);
    CHECK(session.load_warnings().empty());
    CHECK(model_count(session) == 0);
    std::filesystem::remove(path);
}

TEST(session_open_converts_numeric_attributes_with_warnings) {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "ultrasimple_attribute_numbers.usm";
    write_all(path, file_with("\"revision\": 3, \"title\": \"T\"",
                              "\"mass\": 12.5, \"part\": \"base\""));
    Session session = Session::open(path);
    CHECK(session.load_warnings().size() == 2);
    bool saw_model = false;
    bool saw_shape = false;
    for (const std::string& warning : session.load_warnings()) {
        saw_model = saw_model || contains(warning, "model: attribute 'revision' was a number");
        saw_shape = saw_shape || contains(warning, "shapes[0] 'b': attribute 'mass' was a number");
    }
    CHECK(saw_model);
    CHECK(saw_shape);
    CHECK(model_attribute(session, "revision") == "3");
    CHECK(model_attribute(session, "title") == "T");
    CHECK(attribute(session, "b", "mass") == "12.5");
    CHECK(attribute(session, "b", "part") == "base");

    ok(session, "save");
    const std::string text = read_all(path);
    CHECK(contains(text, "\"revision\": \"3\""));
    CHECK(contains(text, "\"mass\": \"12.5\""));
    Session reloaded = Session::open(path);
    CHECK(reloaded.load_warnings().empty());
    std::filesystem::remove(path);
}

TEST(session_open_refuses_attribute_values_that_are_not_text_or_numbers) {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "ultrasimple_attribute_bad.usm";
    write_all(path, file_with("\"x\": true", ""));
    bool model_refused = false;
    try {
        (void)Session::open(path);
    } catch (const cmd::SessionError& error) {
        model_refused = contains(error.what(), "attributes.x");
    }
    CHECK(model_refused);

    write_all(path, file_with("", "\"y\": [1]"));
    bool shape_refused = false;
    try {
        (void)Session::open(path);
    } catch (const cmd::SessionError& error) {
        shape_refused = contains(error.what(), "shapes[0].attributes.y");
    }
    CHECK(shape_refused);
    std::filesystem::remove(path);
}
