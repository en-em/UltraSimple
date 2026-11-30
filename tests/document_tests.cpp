#include <string>
#include <vector>

#include "core/document.hpp"
#include "core/document_error.hpp"
#include "core/uuid.hpp"
#include "test_framework.hpp"

using ultrasimple::core::Document;
using ultrasimple::core::DocumentError;
using ultrasimple::core::DocumentErrorKind;
using ultrasimple::core::PrimitiveType;
using ultrasimple::core::Uuid;

TEST(uuid_generation_is_32_hex_characters) {
    const Uuid id = Uuid::generate();
    CHECK(id.str().size() == 32);
    CHECK(Uuid::is_valid(id.str()));
}

TEST(uuid_generation_is_unique) {
    const Uuid a = Uuid::generate();
    const Uuid b = Uuid::generate();
    CHECK(a != b);
}

TEST(uuid_parse_round_trip) {
    const Uuid original = Uuid::generate();
    Uuid parsed;
    CHECK(Uuid::parse(original.str(), parsed));
    CHECK(parsed == original);
}

TEST(uuid_parse_rejects_short_strings) {
    Uuid parsed;
    CHECK(!Uuid::parse("abc", parsed));
}

TEST(uuid_parse_rejects_non_hex) {
    Uuid parsed;
    CHECK(!Uuid::parse("zzzzzzzzzzzzzzzzzzzzzzzzzzzzzzzz", parsed));
}

TEST(new_document_has_a_default_coordinate_system) {
    const Document document;
    CHECK(document.coordinate_system_count() == 1);
    CHECK(document.default_coordinate_system() == "origin");
}

TEST(parameters_can_be_added_and_found) {
    Document document;
    const Uuid id = document.add_parameter("w", "2.5");
    CHECK(document.parameter_count() == 1);
    const auto* parameter = document.parameter(id);
    CHECK(parameter != nullptr);
    CHECK(parameter->name() == "w");
    CHECK(parameter->source() == "2.5");
    CHECK(parameter->is_numeric_literal());
}

TEST(expression_parameter_is_not_a_numeric_literal) {
    Document document;
    const Uuid id = document.add_parameter("h", "w * 2");
    CHECK(!document.parameter(id)->is_numeric_literal());
}

TEST(shapes_reference_a_coordinate_system_by_uuid) {
    Document document;
    const Uuid system = document.resolve_or_throw("origin");
    const Uuid shape_id = document.add_shape("C1", PrimitiveType::Cuboid, system);
    const auto* shape = document.shape(shape_id);
    CHECK(shape != nullptr);
    CHECK(shape->coordinate_system() == system);
}

TEST(shape_with_unknown_coordinate_system_is_rejected) {
    Document document;
    bool caught = false;
    try {
        document.add_shape("C1", PrimitiveType::Cuboid, Uuid::generate());
    } catch (const DocumentError& error) {
        caught = error.kind() == DocumentErrorKind::UnknownEntity;
    }
    CHECK(caught);
}

TEST(removing_an_entity_tombstones_it) {
    Document document;
    const Uuid id = document.add_parameter("w", "1");
    document.remove_entity(id);
    CHECK(document.parameter_count() == 0);
    CHECK(document.is_tombstoned(id));
}

TEST(tombstone_retains_the_old_name) {
    Document document;
    const Uuid id = document.add_parameter("w", "1");
    document.remove_entity(id);
    const auto* stone = document.tombstone(id);
    CHECK(stone != nullptr);
    CHECK(stone->name == "w");
}

TEST(names_of_removed_entities_are_reusable) {
    Document document;
    const Uuid first = document.add_parameter("w", "1");
    document.remove_entity(first);
    const Uuid second = document.add_parameter("w", "2");
    CHECK(second != first);
    CHECK(document.resolve("w").has_value());
    CHECK(document.resolve("w").value() == second);
}

TEST(resolving_an_unknown_name_reports_unknown) {
    const Document document;
    bool caught = false;
    try {
        (void)document.resolve_or_throw("missing");
    } catch (const DocumentError& error) {
        caught = error.kind() == DocumentErrorKind::UnknownName;
    }
    CHECK(caught);
}

TEST(rename_preserves_identity) {
    Document document;
    const Uuid id = document.add_parameter("w", "1");
    document.rename_entity(id, "width");
    CHECK(document.resolve("width").value() == id);
    CHECK(!document.resolve("w").has_value());
}

TEST(candidates_for_returns_single_match) {
    Document document;
    const Uuid id = document.add_parameter("w", "1");
    const auto matches = document.candidates_for("w");
    CHECK(matches.size() == 1);
    CHECK(matches.front() == id);
}

TEST(clean_document_reports_no_ambiguous_names) {
    const Document document;
    CHECK(document.ambiguous_names().empty());
}

TEST(qualified_name_resolves_to_the_dimension_expression) {
    Document document;
    const Uuid system = document.resolve_or_throw("origin");
    const Uuid shape_id = document.add_shape("C1", PrimitiveType::Cuboid, system);
    document.shape(shape_id)->set_dimensions({"1", "2", "3"});

    const auto width = document.resolve_qualified("C1.width");
    const auto height = document.resolve_qualified("C1.height");
    const auto depth = document.resolve_qualified("C1.depth");

    CHECK(width.has_value());
    CHECK(width.value() == "1");
    CHECK(height.has_value());
    CHECK(height.value() == "2");
    CHECK(depth.has_value());
    CHECK(depth.value() == "3");
}

TEST(qualified_name_with_unknown_field_is_unresolved) {
    Document document;
    const Uuid system = document.resolve_or_throw("origin");
    document.add_shape("C1", PrimitiveType::Cuboid, system);
    CHECK(!document.resolve_qualified("C1.nonexistent").has_value());
}

TEST(qualified_name_without_separator_is_unresolved) {
    const Document document;
    CHECK(!document.resolve_qualified("C1").has_value());
}

TEST(empty_name_is_rejected) {
    Document document;
    bool caught = false;
    try {
        document.add_parameter("", "1");
    } catch (const DocumentError& error) {
        caught = error.kind() == DocumentErrorKind::InvalidArgument;
    }
    CHECK(caught);
}
