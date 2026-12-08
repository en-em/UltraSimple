#include <string>

#include "core/document.hpp"
#include "core/evaluator.hpp"
#include "core/expression_text.hpp"
#include "io/file_data.hpp"
#include "io/snapshot.hpp"
#include "test_framework.hpp"

using ultrasimple::core::Document;
using ultrasimple::core::ModelEvaluator;
using ultrasimple::core::PrimitiveType;
using ultrasimple::core::Uuid;
using namespace ultrasimple::io;

namespace {

Document named_document(Uuid& w, Uuid& h, Uuid& shape) {
    Document document;
    w = document.add_parameter("w", "2");
    h = document.add_parameter("h", "w * 3");
    const Uuid origin = document.resolve_or_throw("origin");
    shape = document.add_shape("C1", PrimitiveType::Cuboid, origin);
    auto* c1 = document.shape(shape);
    c1->set_dimensions({"w", "h + 1", "C1.width"});
    c1->set_position({"0", "0", "h"});
    return document;
}

}  // namespace

TEST(snapshot_writes_parameter_expressions_in_identity_form) {
    Uuid w, h, shape;
    const Document document = named_document(w, h, shape);
    const FileData data = snapshot(document);
    CHECK(data.parameters[1].expr == "@" + w.str() + " * 3");
}

TEST(snapshot_writes_shape_dimensions_and_position_in_identity_form) {
    Uuid w, h, shape;
    const Document document = named_document(w, h, shape);
    const FileData data = snapshot(document);
    const auto& saved = data.shapes.front();
    CHECK(saved.dimensions[0] == "@" + w.str());
    CHECK(saved.dimensions[1] == "@" + h.str() + " + 1");
    CHECK(saved.dimensions[2] == "@" + shape.str() + ".width");
    CHECK(saved.position[0] == "0");
    CHECK(saved.position[2] == "@" + h.str());
}

TEST(snapshot_does_not_change_the_document) {
    Uuid w, h, shape;
    const Document document = named_document(w, h, shape);
    (void)snapshot(document);
    CHECK(document.parameter(h)->source() == "w * 3");
}

TEST(a_saved_model_evaluates_after_loading) {
    Uuid w, h, shape;
    const Document document = named_document(w, h, shape);
    LoadResult loaded = build_document(snapshot(document));
    CHECK(loaded.warnings.empty());
    ModelEvaluator evaluator(loaded.document);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(h).value(), 6.0, 1e-12);
    CHECK_NEAR(evaluator.dimension_value(shape, 1).value(), 7.0, 1e-12);
}

TEST(a_loaded_model_survives_a_rename) {
    Uuid w, h, shape;
    const Document document = named_document(w, h, shape);
    LoadResult loaded = build_document(snapshot(document));
    loaded.document.rename_entity(w, "width");
    ModelEvaluator evaluator(loaded.document);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(h).value(), 6.0, 1e-12);
}

TEST(saving_a_loaded_model_changes_nothing) {
    Uuid w, h, shape;
    const Document document = named_document(w, h, shape);
    const FileData first = snapshot(document);
    const FileData second = snapshot(build_document(first).document);
    CHECK(first == second);
}

TEST(a_model_saved_before_a_rename_shows_the_new_name) {
    Uuid w, h, shape;
    const Document document = named_document(w, h, shape);
    LoadResult loaded = build_document(snapshot(document));
    loaded.document.rename_entity(w, "width");
    const auto shown = ultrasimple::core::to_display_form(
        loaded.document, loaded.document.parameter(h)->source());
    CHECK(shown.text == "width * 3");
}

TEST(an_unresolvable_name_is_saved_as_written) {
    Document document;
    document.add_parameter("a", "missing + 1");
    const FileData data = snapshot(document);
    CHECK(data.parameters.front().expr == "missing + 1");
}

TEST(an_ambiguous_name_is_saved_as_written) {
    Document document;
    document.add_parameter("w", "1");
    document.add_parameter("w", "2");
    document.add_parameter("x", "w + 1");
    const FileData data = snapshot(document);
    CHECK(data.parameters.back().expr == "w + 1");
}

TEST(a_broken_expression_is_saved_as_written) {
    Document document;
    document.add_parameter("a", "1 +");
    CHECK(snapshot(document).parameters.front().expr == "1 +");
}

TEST(a_deleted_reference_survives_a_save_and_reports_the_old_name) {
    Document document;
    const Uuid w = document.add_parameter("old_width", "2");
    const Uuid h = document.add_parameter("h", "old_width * 2");
    // Expressions are stored in identity form on input (the command layer will
    // do this); only then can a later deletion be recognised.
    document.parameter(h)->set_source(
        ultrasimple::core::to_identity_form(document, "old_width * 2").text);
    document.remove_entity(w);

    LoadResult loaded = build_document(snapshot(document));
    ModelEvaluator evaluator(loaded.document);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(report.problems.front().message.find("deleted entity 'old_width'") != std::string::npos);
}

TEST(a_name_deleted_before_saving_is_saved_as_written) {
    // Limitation: an expression still holding a raw name cannot be converted
    // once its entity is gone. It is saved as written and reports an unknown name.
    Document document;
    const Uuid w = document.add_parameter("old_width", "2");
    document.add_parameter("h", "old_width * 2");
    document.remove_entity(w);

    const FileData data = snapshot(document);
    CHECK(data.parameters.front().expr == "old_width * 2");
    LoadResult loaded = build_document(data);
    ModelEvaluator evaluator(loaded.document);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(report.problems.front().message.find("unknown name 'old_width'") != std::string::npos);
}
