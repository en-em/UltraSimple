#include <string>

#include "core/document.hpp"
#include "core/evaluator.hpp"
#include "io/file_data.hpp"
#include "io/snapshot.hpp"
#include "test_framework.hpp"

using ultrasimple::core::Document;
using ultrasimple::core::ModelEvaluator;
using ultrasimple::core::PrimitiveType;
using ultrasimple::core::Uuid;
using namespace ultrasimple::io;

namespace {

const std::string kA = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa1";
const std::string kB = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa2";
const std::string kC = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa3";
const std::string kD = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa4";

bool has_warning(const LoadResult& result, const std::string& text) {
    for (const auto& warning : result.warnings) {
        if (warning.find(text) != std::string::npos) {
            return true;
        }
    }
    return false;
}

template <typename Action>
bool throws_format_error(Action action, const std::string& path) {
    try {
        action();
    } catch (const FormatError& error) {
        return error.path() == path;
    }
    return false;
}

Document sample_document() {
    Document document;
    document.add_parameter("w", "2.5");
    document.add_parameter("h", "w * 2");
    const Uuid origin = document.resolve_or_throw("origin");
    const Uuid child = document.add_coordinate_system("lifted", origin);
    document.coordinate_system(child)->set_shift({"0", "0", "1"});
    document.coordinate_system(child)->set_rotate({"0", "0", "90"});
    const Uuid shape = document.add_shape("C1", PrimitiveType::Box, child);
    auto* c1 = document.shape(shape);
    c1->set_dimensions({"w", "h", "3"});
    c1->set_position({"0", "1", "w"});
    c1->set_color("#ff8800");
    c1->set_opacity(0.5);
    c1->set_attribute("part", "base");
    c1->set_attribute("mass", "12.5");
    const Uuid gone = document.add_parameter("gone", "1");
    document.remove_entity(gone);
    return document;
}

FileData minimal_file() {
    FileData data;
    data.coordinate_systems.push_back({kA, "origin", std::nullopt});
    data.parameters.push_back({kB, "w", "2"});
    ShapeData shape;
    shape.id = kC;
    shape.name = "C1";
    shape.type = "box";
    shape.coordinate_system = kA;
    shape.dimensions = {"w", "1", "1"};
    data.shapes.push_back(shape);
    return data;
}

}  // namespace

TEST(snapshot_captures_every_kind_of_entity) {
    const Document document = sample_document();
    const FileData data = snapshot(document);
    CHECK(data.format_version == kFormatVersion);
    CHECK(data.coordinate_systems.size() == 2);
    CHECK(data.parameters.size() == 2);
    CHECK(data.shapes.size() == 1);
    CHECK(data.tombstones.size() == 1);
    CHECK(data.tombstones.front().name == "gone");
    CHECK(data.tombstones.front().kind == "parameter");
    CHECK(data.shapes.front().type == "box");
    CHECK(data.shapes.front().attributes.at("mass") == "12.5");
    CHECK(data.shapes.front().attributes.at("part") == "base");
    CHECK(data.shapes.front().numeric_attributes.empty());
}

TEST(snapshot_captures_shift_and_rotate) {
    const FileData data = snapshot(sample_document());
    const auto& lifted = data.coordinate_systems.back();
    CHECK(lifted.name == "lifted");
    CHECK(lifted.shift == (std::vector<std::string>{"0", "0", "1"}));
    CHECK(lifted.rotate == (std::vector<std::string>{"0", "0", "90"}));
}

TEST(a_snapshot_survives_build_and_snapshot_again) {
    const Document document = sample_document();
    const FileData first = snapshot(document);
    const LoadResult loaded = build_document(first);
    CHECK(loaded.warnings.empty());
    CHECK(snapshot(loaded.document) == first);
}

TEST(a_loaded_document_keeps_identities) {
    const Document document = sample_document();
    const LoadResult loaded = build_document(snapshot(document));
    const Uuid original = document.resolve_or_throw("C1");
    CHECK(loaded.document.shape(original) != nullptr);
    CHECK(loaded.document.shape(original)->name() == "C1");
}

TEST(a_loaded_document_keeps_attributes) {
    const LoadResult loaded = build_document(snapshot(sample_document()));
    const Uuid id = loaded.document.resolve_or_throw("C1");
    const auto& attributes = loaded.document.shape(id)->attributes();
    CHECK(attributes.size() == 2);
    CHECK(attributes.at("part") == "base");
    CHECK(attributes.at("mass") == "12.5");
}

TEST(a_loaded_document_can_be_evaluated) {
    LoadResult loaded = build_document(snapshot(sample_document()));
    ModelEvaluator evaluator(loaded.document);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(loaded.document.resolve_or_throw("h")).value(), 5.0,
               1e-12);
}

TEST(a_loaded_document_has_no_invented_entities) {
    const LoadResult loaded = build_document(minimal_file());
    CHECK(loaded.document.coordinate_system_count() == 1);
    CHECK(loaded.document.parameter_count() == 1);
    CHECK(loaded.document.shape_count() == 1);
}

TEST(coordinate_systems_may_be_listed_child_first) {
    FileData data = minimal_file();
    data.coordinate_systems.insert(data.coordinate_systems.begin(),
                                   {kD, "child", kA});
    const LoadResult loaded = build_document(data);
    CHECK(loaded.warnings.empty());
    CHECK(loaded.document.coordinate_system_count() == 2);
}

TEST(a_coordinate_system_cycle_is_skipped_with_warnings) {
    FileData data = minimal_file();
    data.coordinate_systems.push_back({kD, "loop1", kB});
    data.coordinate_systems.push_back({kB, "loop2", kD});
    data.parameters.clear();
    data.shapes.clear();
    const LoadResult loaded = build_document(data);
    CHECK(loaded.document.coordinate_system_count() == 1);
    CHECK(has_warning(loaded, "loop1"));
    CHECK(has_warning(loaded, "loop2"));
}

TEST(a_shape_with_a_dangling_coordinate_system_is_skipped) {
    FileData data = minimal_file();
    data.shapes.front().coordinate_system = kD;
    const LoadResult loaded = build_document(data);
    CHECK(loaded.document.shape_count() == 0);
    CHECK(has_warning(loaded, "shapes[0] 'C1'"));
    CHECK(has_warning(loaded, "skipped"));
}

TEST(a_duplicate_id_is_skipped_with_a_warning) {
    FileData data = minimal_file();
    data.parameters.push_back({kB, "other", "9"});
    const LoadResult loaded = build_document(data);
    CHECK(loaded.document.parameter_count() == 1);
    CHECK(has_warning(loaded, "parameters[1] 'other'"));
}

TEST(duplicate_names_load_and_are_reported) {
    FileData data = minimal_file();
    data.parameters.push_back({kD, "w", "7"});
    const LoadResult loaded = build_document(data);
    CHECK(loaded.document.parameter_count() == 2);
    CHECK(has_warning(loaded, "name 'w'"));
    CHECK(has_warning(loaded, "rename"));
}

TEST(an_empty_name_is_skipped_not_fatal) {
    FileData data = minimal_file();
    data.parameters.push_back({kD, "", "7"});
    const LoadResult loaded = build_document(data);
    CHECK(loaded.document.parameter_count() == 1);
    CHECK(has_warning(loaded, "parameters[1]"));
}

TEST(a_wrong_dimension_count_loads_with_a_warning) {
    FileData data = minimal_file();
    data.shapes.front().dimensions = {"1", "2"};
    const LoadResult loaded = build_document(data);
    CHECK(loaded.document.shape_count() == 1);
    CHECK(has_warning(loaded, "expected 3"));
}

TEST(a_wrong_shift_count_loads_with_a_warning) {
    FileData data = minimal_file();
    data.coordinate_systems.front().shift = {"1", "2"};
    const LoadResult loaded = build_document(data);
    CHECK(loaded.document.coordinate_system_count() == 1);
    CHECK(has_warning(loaded, "shift must have 3 components"));
}

TEST(tombstones_are_restored_and_block_id_reuse) {
    FileData data = minimal_file();
    data.tombstones.push_back({kD, "old", "shape"});
    const LoadResult loaded = build_document(data);
    CHECK(loaded.document.is_tombstoned(Uuid::generate()) == false);
    CHECK(loaded.document.tombstones().size() == 1);
    CHECK(loaded.document.tombstones().front().name == "old");
}

TEST(a_tombstone_that_clashes_with_a_live_entity_is_skipped) {
    FileData data = minimal_file();
    data.tombstones.push_back({kB, "w", "parameter"});
    const LoadResult loaded = build_document(data);
    CHECK(loaded.document.tombstones().empty());
    CHECK(has_warning(loaded, "tombstones[0]"));
}

TEST(a_malformed_uuid_is_a_format_error_with_a_path) {
    FileData data = minimal_file();
    data.shapes.front().id = "not-a-uuid";
    CHECK(throws_format_error([&] { (void)build_document(data); }, "shapes[0].id"));
}

TEST(a_malformed_parent_uuid_names_the_field) {
    FileData data = minimal_file();
    data.coordinate_systems.push_back({kD, "c", std::string("zz")});
    CHECK(throws_format_error([&] { (void)build_document(data); },
                              "coordinate_systems[1].parent"));
}

TEST(an_unknown_shape_type_is_a_format_error) {
    FileData data = minimal_file();
    data.shapes.front().type = "torus";
    CHECK(throws_format_error([&] { (void)build_document(data); }, "shapes[0].type"));
}

TEST(the_old_name_cuboid_is_no_longer_a_shape_type) {
    FileData data = minimal_file();
    data.shapes.front().type = "cuboid";
    CHECK(throws_format_error([&] { (void)build_document(data); }, "shapes[0].type"));
}

TEST(an_unknown_tombstone_kind_is_a_format_error) {
    FileData data = minimal_file();
    data.tombstones.push_back({kD, "x", "gizmo"});
    CHECK(throws_format_error([&] { (void)build_document(data); }, "tombstones[0].kind"));
}

TEST(a_newer_or_invalid_version_is_refused) {
    FileData data = minimal_file();
    data.format_version = kFormatVersion + 1;
    CHECK(throws_format_error([&] { (void)build_document(data); }, "format_version"));
    data.format_version = 0;
    CHECK(throws_format_error([&] { (void)build_document(data); }, "format_version"));
}

TEST(uppercase_uuids_are_accepted_and_normalised) {
    FileData data = minimal_file();
    data.parameters.front().id = "AAAAAAAAAAAAAAAAAAAAAAAAAAAAAAA2";
    const LoadResult loaded = build_document(data);
    CHECK(loaded.document.parameter(Uuid::generate()) == nullptr);
    CHECK(snapshot(loaded.document).parameters.front().id == kB);
}

TEST(names_round_trip_between_primitives_and_text) {
    for (const auto type : {PrimitiveType::Box, PrimitiveType::Pyramid,
                            PrimitiveType::TruncatedPyramid, PrimitiveType::Cone,
                            PrimitiveType::TruncatedCone, PrimitiveType::Sphere}) {
        CHECK(primitive_from_name(primitive_name(type)).value() == type);
    }
    CHECK(primitive_name(PrimitiveType::Box) == "box");
    CHECK(!primitive_from_name("torus").has_value());
    CHECK(!primitive_from_name("cuboid").has_value());
}
