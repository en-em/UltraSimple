#include <filesystem>
#include <string>
#include <vector>

#include "core/document.hpp"
#include "core/evaluator.hpp"
#include "io/file_data.hpp"
#include "io/file_util.hpp"
#include "io/json_format.hpp"
#include "io/snapshot.hpp"
#include "test_framework.hpp"

using ultrasimple::core::Document;
using ultrasimple::core::ModelEvaluator;
using ultrasimple::core::PrimitiveType;
using ultrasimple::core::Uuid;
using namespace ultrasimple::io;

namespace {

const std::string kA = "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb1";
const std::string kB = "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb2";

Document sample_document() {
    Document document;
    document.add_parameter("w", "2.5");
    const Uuid origin = document.resolve_or_throw("origin");
    const Uuid shape = document.add_shape("C1", PrimitiveType::Box, origin);
    auto* c1 = document.shape(shape);
    c1->set_dimensions({"w", "w * 2", "3"});
    c1->set_color("#ff8800");
    c1->set_opacity(0.25);
    c1->set_attribute("part", "base \"A\"");
    c1->set_attribute("count", "5");
    c1->set_attribute("mass", "12.5");
    const Uuid gone = document.add_parameter("gone", "1");
    document.remove_entity(gone);
    return document;
}

template <typename Action>
bool throws_at(Action action, const std::string& path) {
    try {
        action();
    } catch (const FormatError& error) {
        return error.path() == path;
    }
    return false;
}

bool has_warning(const LoadResult& result, const std::string& text) {
    for (const auto& warning : result.warnings) {
        if (warning.find(text) != std::string::npos) {
            return true;
        }
    }
    return false;
}

std::string minimal_json(const std::string& shape_body) {
    return R"({"format_version": 1,
      "coordinate_systems": [{"id": ")" + kA + R"(", "name": "origin"}],
      "shapes": [)" + shape_body + R"(]})";
}

const std::string kGoodShape = R"({"id": ")" + kB + R"(", "name": "C1", "type": "box",
      "coordinate_system": ")" + kA + R"(", "dimensions": ["1", "2", "3"]})";

std::string shape_with_attributes(const std::string& attributes) {
    return R"({"id": ")" + kB + R"(", "name": "C1", "type": "box",
        "coordinate_system": ")" + kA + R"(", "dimensions": ["1", "2", "3"],
        "attributes": )" + attributes + "}";
}

}  // namespace

TEST(json_text_round_trips_through_file_data) {
    const FileData data = snapshot(sample_document());
    CHECK(parse_json_text(to_json_text(data)) == data);
}

TEST(saving_twice_gives_identical_text) {
    const FileData data = snapshot(sample_document());
    const std::string first = to_json_text(data);
    const std::string second = to_json_text(parse_json_text(first));
    CHECK(first == second);
}

TEST(json_text_ends_with_a_newline_and_is_indented) {
    const std::string text = to_json_text(snapshot(sample_document()));
    CHECK(!text.empty());
    CHECK(text.back() == '\n');
    CHECK(text.find("\n  \"") != std::string::npos);
}

TEST(attributes_are_text_and_survive_a_round_trip) {
    const FileData loaded = parse_json_text(to_json_text(snapshot(sample_document())));
    const auto& attributes = loaded.shapes.front().attributes;
    CHECK(attributes.size() == 3);
    CHECK(attributes.at("part") == "base \"A\"");
    CHECK(attributes.at("count") == "5");
    CHECK(attributes.at("mass") == "12.5");
    CHECK(loaded.shapes.front().numeric_attributes.empty());
}

TEST(attributes_are_always_written_as_json_strings) {
    const std::string text = to_json_text(snapshot(sample_document()));
    CHECK(text.find("\"count\": \"5\"") != std::string::npos);
    CHECK(text.find("\"mass\": \"12.5\"") != std::string::npos);
    CHECK(text.find("\"count\": 5") == std::string::npos);
}

TEST(a_numeric_attribute_in_a_file_is_converted_to_text) {
    const FileData data = parse_json_text(minimal_json(
        shape_with_attributes(R"({"count": 5, "mass": 12.5, "part": "base"})")));
    const auto& shape = data.shapes.front();
    CHECK(shape.attributes.at("count") == "5");
    CHECK(shape.attributes.at("mass") == "12.5");
    CHECK(shape.attributes.at("part") == "base");
    CHECK((shape.numeric_attributes == std::vector<std::string>{"count", "mass"}));
}

TEST(converted_attributes_warn_on_load_and_are_saved_as_text) {
    const FileData data = parse_json_text(minimal_json(
        shape_with_attributes(R"({"count": 5, "mass": 12.5, "part": "base"})")));
    const LoadResult loaded = build_document(data);
    CHECK(loaded.document.shape_count() == 1);
    CHECK(loaded.warnings.size() == 2);
    CHECK(has_warning(loaded, "shapes[0] 'C1'"));
    CHECK(has_warning(loaded, "attribute 'count' was a number"));
    CHECK(has_warning(loaded, "attribute 'mass' was a number"));
    CHECK(!has_warning(loaded, "attribute 'part'"));

    const std::string saved = to_json_text(snapshot(loaded.document));
    CHECK(saved.find("\"mass\": \"12.5\"") != std::string::npos);
    CHECK(saved.find("\"count\": \"5\"") != std::string::npos);
    CHECK(build_document(parse_json_text(saved)).warnings.empty());
}

TEST(attribute_values_that_are_not_text_or_numbers_are_reported) {
    for (const char* value : {"true", "null", "[1]", "{}"}) {
        const std::string attributes = std::string(R"({"x": )") + value + "}";
        CHECK(throws_at(
            [&] { (void)parse_json_text(minimal_json(shape_with_attributes(attributes))); },
            "shapes[0].attributes.x"));
    }
}

TEST(an_empty_attribute_value_is_kept) {
    const FileData data = parse_json_text(
        minimal_json(shape_with_attributes(R"({"note": ""})")));
    CHECK(data.shapes.front().attributes.at("note").empty());
    CHECK(data.shapes.front().numeric_attributes.empty());
}

TEST(a_whole_document_survives_save_and_load) {
    const Document original = sample_document();
    const std::string text = to_json_text(snapshot(original));
    LoadResult loaded = build_document(parse_json_text(text));
    CHECK(loaded.warnings.empty());
    CHECK(to_json_text(snapshot(loaded.document)) == text);

    ModelEvaluator evaluator(loaded.document);
    CHECK(evaluator.evaluate().ok());
}

TEST(a_file_can_be_saved_and_loaded_from_disk) {
    const auto directory = std::filesystem::temp_directory_path() / "ultrasimple_test_json";
    std::filesystem::remove_all(directory);
    std::filesystem::create_directories(directory);
    const auto path = directory / "model.usm";

    const Document original = sample_document();
    write_text_file_atomic(path, to_json_text(snapshot(original)));
    const LoadResult loaded = build_document(parse_json_text(read_text_file(path)));
    CHECK(snapshot(loaded.document) == snapshot(original));
    std::filesystem::remove_all(directory);
}

TEST(optional_arrays_may_be_absent) {
    const FileData data = parse_json_text(R"({"format_version": 1})");
    CHECK(data.coordinate_systems.empty());
    CHECK(data.shapes.empty());
    CHECK(data.parameters.empty());
    CHECK(data.tombstones.empty());
}

TEST(optional_shape_fields_get_defaults) {
    const FileData data = parse_json_text(minimal_json(kGoodShape));
    const auto& shape = data.shapes.front();
    CHECK(shape.position.size() == 3);
    CHECK(shape.color == "#cccccc");
    CHECK_NEAR(shape.opacity, 1.0, 1e-12);
    CHECK(shape.attributes.empty());
    CHECK(!data.coordinate_systems.front().parent.has_value());
}

TEST(a_coordinate_system_without_shift_and_rotate_is_the_identity) {
    const FileData data = parse_json_text(minimal_json(kGoodShape));
    const std::vector<std::string> zeros{"0", "0", "0"};
    CHECK(data.coordinate_systems.front().shift == zeros);
    CHECK(data.coordinate_systems.front().rotate == zeros);
}

TEST(shift_and_rotate_are_read_and_written) {
    const FileData data = parse_json_text(
        R"({"format_version": 1, "coordinate_systems":
            [{"id": ")" + kA + R"(", "name": "o", "shift": ["1", "w", "3"],
              "rotate": ["0", "0", "90"]}]})");
    const auto& system = data.coordinate_systems.front();
    CHECK(system.shift == (std::vector<std::string>{"1", "w", "3"}));
    CHECK(system.rotate == (std::vector<std::string>{"0", "0", "90"}));
    CHECK(parse_json_text(to_json_text(data)) == data);
}

TEST(a_wrong_shift_type_reports_its_path) {
    CHECK(throws_at(
        [&] {
            (void)parse_json_text(
                R"({"format_version": 1, "coordinate_systems":
                    [{"id": ")" + kA + R"(", "name": "o", "shift": [1, 2, 3]}]})");
        },
        "coordinate_systems[0].shift[0]"));
}

TEST(unknown_fields_are_ignored) {
    const FileData data = parse_json_text(
        R"({"format_version": 1, "future_thing": [1, 2, 3],
            "parameters": [{"id": ")" + kA + R"(", "name": "w", "expr": "1", "extra": true}]})");
    CHECK(data.parameters.size() == 1);
}

TEST(null_parent_means_a_root_coordinate_system) {
    const FileData data = parse_json_text(
        R"({"format_version": 1, "coordinate_systems":
            [{"id": ")" + kA + R"(", "name": "o", "parent": null}]})");
    CHECK(!data.coordinate_systems.front().parent.has_value());
}

TEST(invalid_json_is_a_format_error) {
    CHECK(throws_at([] { (void)parse_json_text("{ not json"); }, ""));
    CHECK(throws_at([] { (void)parse_json_text(""); }, ""));
}

TEST(a_missing_version_is_reported) {
    CHECK(throws_at([] { (void)parse_json_text("{}"); }, "format_version"));
}

TEST(a_non_integer_version_is_reported) {
    CHECK(throws_at([] { (void)parse_json_text(R"({"format_version": "1"})"); },
                    "format_version"));
}

TEST(a_newer_version_is_refused_before_anything_else_is_read) {
    CHECK(throws_at([] { (void)parse_json_text(R"({"format_version": 99, "shapes": 7})"); },
                    "format_version"));
}

TEST(a_missing_field_reports_its_path) {
    const std::string body = R"({"id": ")" + kB + R"(", "name": "C1", "type": "box",
        "dimensions": ["1"]})";
    CHECK(throws_at([&] { (void)parse_json_text(minimal_json(body)); },
                    "shapes[0].coordinate_system"));
}

TEST(a_wrong_type_reports_its_path) {
    const std::string body = R"({"id": ")" + kB + R"(", "name": "C1", "type": "box",
        "coordinate_system": ")" + kA + R"(", "dimensions": ["1", 2]})";
    CHECK(throws_at([&] { (void)parse_json_text(minimal_json(body)); },
                    "shapes[0].dimensions[1]"));
}

TEST(an_array_where_an_object_is_expected_is_reported) {
    CHECK(throws_at([] { (void)parse_json_text(R"({"format_version": 1, "shapes": [1]})"); },
                    "shapes[0]"));
}

TEST(a_non_array_section_is_reported) {
    CHECK(throws_at([] { (void)parse_json_text(R"({"format_version": 1, "shapes": {}})"); },
                    "shapes"));
}

TEST(an_attribute_that_is_neither_string_nor_number_is_reported) {
    const std::string body = R"({"id": ")" + kB + R"(", "name": "C1", "type": "box",
        "coordinate_system": ")" + kA + R"(", "dimensions": ["1", "2", "3"],
        "attributes": {"flag": true}})";
    CHECK(throws_at([&] { (void)parse_json_text(minimal_json(body)); },
                    "shapes[0].attributes.flag"));
}

TEST(a_bad_opacity_type_is_reported) {
    const std::string body = R"({"id": ")" + kB + R"(", "name": "C1", "type": "box",
        "coordinate_system": ")" + kA + R"(", "dimensions": ["1", "2", "3"],
        "opacity": "half"})";
    CHECK(throws_at([&] { (void)parse_json_text(minimal_json(body)); }, "shapes[0].opacity"));
}

TEST(a_hand_written_file_loads_end_to_end) {
    const std::string text = minimal_json(kGoodShape);
    const LoadResult loaded = build_document(parse_json_text(text));
    CHECK(loaded.warnings.empty());
    CHECK(loaded.document.shape_count() == 1);
    CHECK(loaded.document.default_coordinate_system() == "origin");
}

TEST(a_hand_edited_duplicate_name_loads_with_a_warning) {
    const std::string text = R"({"format_version": 1, "parameters": [
        {"id": ")" + kA + R"(", "name": "w", "expr": "1"},
        {"id": ")" + kB + R"(", "name": "w", "expr": "2"}]})";
    const LoadResult loaded = build_document(parse_json_text(text));
    CHECK(loaded.document.parameter_count() == 2);
    CHECK(!loaded.warnings.empty());
}
