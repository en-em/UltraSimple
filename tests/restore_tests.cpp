#include <string>

#include "core/document.hpp"
#include "core/document_error.hpp"
#include "core/uuid.hpp"
#include "test_framework.hpp"

using ultrasimple::core::Document;
using ultrasimple::core::DocumentError;
using ultrasimple::core::DocumentErrorKind;
using ultrasimple::core::PrimitiveType;
using ultrasimple::core::Tombstone;
using ultrasimple::core::Uuid;
using ultrasimple::core::EntityKind;

namespace {

template <typename Action>
bool throws_kind(Action action, DocumentErrorKind kind) {
    try {
        action();
    } catch (const DocumentError& error) {
        return error.kind() == kind;
    }
    return false;
}

}  // namespace

TEST(empty_document_has_no_entities) {
    const Document document = Document::empty();
    CHECK(document.coordinate_system_count() == 0);
    CHECK(document.parameter_count() == 0);
    CHECK(document.shape_count() == 0);
    CHECK(document.tombstones().empty());
}

TEST(restored_entities_keep_their_ids) {
    Document document = Document::empty();
    const Uuid system = Uuid::generate();
    const Uuid parameter = Uuid::generate();
    const Uuid shape = Uuid::generate();
    document.restore_coordinate_system(system, "origin", std::nullopt);
    document.restore_parameter(parameter, "w", "2");
    document.restore_shape(shape, "C1", PrimitiveType::Cuboid, system);

    CHECK(document.coordinate_system(system) != nullptr);
    CHECK(document.parameter(parameter)->source() == "2");
    CHECK(document.shape(shape)->coordinate_system() == system);
    CHECK(document.resolve("C1").value() == shape);
}

TEST(first_root_coordinate_system_becomes_the_default) {
    Document document = Document::empty();
    const Uuid root = Uuid::generate();
    document.restore_coordinate_system(root, "world", std::nullopt);
    document.restore_coordinate_system(Uuid::generate(), "child", root);
    CHECK(document.default_coordinate_system() == "world");
}

TEST(restore_rejects_a_nil_id) {
    Document document = Document::empty();
    CHECK(throws_kind([&] { document.restore_parameter(Uuid{}, "w", "1"); },
                      DocumentErrorKind::InvalidArgument));
}

TEST(restore_rejects_an_id_already_in_use) {
    Document document = Document::empty();
    const Uuid id = Uuid::generate();
    document.restore_parameter(id, "a", "1");
    CHECK(throws_kind([&] { document.restore_parameter(id, "b", "2"); },
                      DocumentErrorKind::InvalidArgument));
    CHECK(document.parameter_count() == 1);
}

TEST(a_tombstoned_id_cannot_be_restored_again) {
    Document document = Document::empty();
    const Uuid id = Uuid::generate();
    document.restore_tombstone(Tombstone{id, "old", EntityKind::Parameter});
    CHECK(document.is_tombstoned(id));
    CHECK(throws_kind([&] { document.restore_parameter(id, "new", "1"); },
                      DocumentErrorKind::InvalidArgument));
}

TEST(restore_shape_needs_an_existing_coordinate_system) {
    Document document = Document::empty();
    CHECK(throws_kind(
        [&] {
            document.restore_shape(Uuid::generate(), "C1", PrimitiveType::Cuboid,
                                   Uuid::generate());
        },
        DocumentErrorKind::UnknownEntity));
    CHECK(document.shape_count() == 0);
}

TEST(restore_coordinate_system_needs_an_existing_parent) {
    Document document = Document::empty();
    CHECK(throws_kind(
        [&] { document.restore_coordinate_system(Uuid::generate(), "c", Uuid::generate()); },
        DocumentErrorKind::UnknownEntity));
}

TEST(restore_allows_duplicate_names) {
    Document document = Document::empty();
    document.restore_parameter(Uuid::generate(), "w", "1");
    document.restore_parameter(Uuid::generate(), "w", "2");
    CHECK(document.parameter_count() == 2);
    CHECK(document.ambiguous_names().size() == 1);
}

TEST(restore_rejects_an_empty_name) {
    Document document = Document::empty();
    CHECK(throws_kind([&] { document.restore_parameter(Uuid::generate(), "", "1"); },
                      DocumentErrorKind::InvalidArgument));
}
