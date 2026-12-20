#include <map>
#include <memory>
#include <string>
#include <vector>

#include "core/child_source.hpp"
#include "core/document.hpp"
#include "core/evaluator.hpp"
#include "core/shape.hpp"
#include "expr/error.hpp"
#include "expr/lexer.hpp"
#include "test_framework.hpp"

using namespace ultrasimple;
using core::ChildSource;
using core::Document;
using core::LoadedChild;
using core::ModelEvaluator;
using core::PrimitiveType;
using core::Uuid;

namespace {

// Model files held in memory, by the path a submodel stores.
class Files : public ChildSource {
public:
    struct Entry {
        std::shared_ptr<Document> document;
        std::shared_ptr<Files> children;
        std::string problem;
    };
    std::map<std::string, Entry> entries;

    LoadedChild load(const core::Submodel& instance) override {
        LoadedChild result;
        result.file_label = instance.path();
        const auto found = entries.find(instance.path());
        if (found == entries.end()) {
            result.problem = "file not found";
            return result;
        }
        if (!found->second.problem.empty()) {
            result.problem = found->second.problem;
            return result;
        }
        result.document = found->second.document;
        result.source = found->second.children;
        return result;
    }
};

struct Leg {
    std::shared_ptr<Document> document;
    Uuid h;
    Uuid b;
};

// A model with a parameter h = 3 and a box b of size (2, 3, 4).
Leg make_leg() {
    Leg leg;
    leg.document = std::make_shared<Document>();
    leg.h = leg.document->add_parameter("h", "3");
    const Uuid origin = leg.document->resolve_or_throw("origin");
    leg.b = leg.document->add_shape("b", PrimitiveType::Box, origin);
    leg.document->shape(leg.b)->set_dimensions({"2", "3", "4"});
    return leg;
}

Uuid add_sub(Document& document, const std::string& name, const std::string& path) {
    return document.add_submodel(name, path, document.resolve_or_throw("origin"));
}

std::string id(const Uuid& uuid) { return "@" + uuid.str(); }

bool mentions(const core::EvaluationReport& report, const std::string& text) {
    for (const auto& problem : report.problems) {
        if (problem.message.find(text) != std::string::npos) {
            return true;
        }
    }
    return false;
}

bool shows_an_id(const core::EvaluationReport& report) {
    return mentions(report, "@");
}

}  // namespace

TEST(a_parameter_of_a_submodel_can_be_read_by_name) {
    Files files;
    files.entries["leg.usm"] = {make_leg().document, nullptr, ""};
    Document top;
    add_sub(top, "foo", "leg.usm");
    const Uuid x = top.add_parameter("x", "foo.h * 2");
    ModelEvaluator evaluator(top, &files);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(x).value(), 6.0, 1e-12);
}

TEST(a_box_dimension_of_a_submodel_can_be_read) {
    Files files;
    files.entries["leg.usm"] = {make_leg().document, nullptr, ""};
    Document top;
    add_sub(top, "foo", "leg.usm");
    const Uuid w = top.add_parameter("w", "foo.b.width");
    const Uuid d = top.add_parameter("d", "foo.b.depth + foo.b.height");
    ModelEvaluator evaluator(top, &files);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(w).value(), 2.0, 1e-12);
    CHECK_NEAR(evaluator.parameter_value(d).value(), 7.0, 1e-12);
}

TEST(identity_form_reads_through_a_submodel) {
    Files files;
    const Leg leg = make_leg();
    files.entries["leg.usm"] = {leg.document, nullptr, ""};
    Document top;
    const Uuid foo = add_sub(top, "foo", "leg.usm");
    const Uuid x = top.add_parameter("x", id(foo) + "." + id(leg.h) + " + " + id(foo) + "." +
                                              id(leg.b) + ".height");
    ModelEvaluator evaluator(top, &files);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(x).value(), 6.0, 1e-12);
}

TEST(a_rename_inside_the_child_does_not_break_identity_references) {
    Files files;
    const Leg leg = make_leg();
    files.entries["leg.usm"] = {leg.document, nullptr, ""};
    Document top;
    const Uuid foo = add_sub(top, "foo", "leg.usm");
    const Uuid x = top.add_parameter("x", id(foo) + "." + id(leg.h));
    leg.document->rename_entity(leg.h, "height");
    ModelEvaluator evaluator(top, &files);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(x).value(), 3.0, 1e-12);
}

TEST(reads_go_through_two_levels) {
    Files files;
    auto inner = std::make_shared<Document>();
    inner->add_parameter("k", "5");
    auto mid = std::make_shared<Document>();
    add_sub(*mid, "inner", "inner.usm");
    auto mid_files = std::make_shared<Files>();
    mid_files->entries["inner.usm"] = {inner, nullptr, ""};
    files.entries["mid.usm"] = {mid, mid_files, ""};

    Document top;
    add_sub(top, "mid", "mid.usm");
    const Uuid x = top.add_parameter("x", "mid.inner.k + 1");
    ModelEvaluator evaluator(top, &files);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(x).value(), 6.0, 1e-12);
}

TEST(a_child_can_read_from_its_own_child) {
    Files files;
    auto inner = std::make_shared<Document>();
    inner->add_parameter("k", "5");
    auto mid = std::make_shared<Document>();
    add_sub(*mid, "inner", "inner.usm");
    mid->add_parameter("y", "inner.k * 2");
    auto mid_files = std::make_shared<Files>();
    mid_files->entries["inner.usm"] = {inner, nullptr, ""};
    files.entries["mid.usm"] = {mid, mid_files, ""};

    Document top;
    add_sub(top, "mid", "mid.usm");
    const Uuid z = top.add_parameter("z", "mid.y");
    ModelEvaluator evaluator(top, &files);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(z).value(), 10.0, 1e-12);
}

TEST(the_same_file_included_twice_gives_independent_copies) {
    Files files;
    files.entries["leg.usm"] = {make_leg().document, nullptr, ""};
    Document top;
    add_sub(top, "a", "leg.usm");
    add_sub(top, "b", "leg.usm");
    const Uuid s = top.add_parameter("s", "a.h + b.h");
    ModelEvaluator evaluator(top, &files);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(s).value(), 6.0, 1e-12);
}

TEST(a_child_that_is_not_read_is_not_loaded) {
    Files files;
    Document top;
    add_sub(top, "foo", "missing.usm");
    top.add_parameter("x", "1");
    ModelEvaluator evaluator(top, &files);
    CHECK(evaluator.evaluate().ok());
}

TEST(a_cycle_inside_a_child_names_the_submodel) {
    Files files;
    auto child = std::make_shared<Document>();
    child->add_parameter("a", "b + 1");
    child->add_parameter("b", "a + 1");
    files.entries["loop.usm"] = {child, nullptr, ""};
    Document top;
    add_sub(top, "foo", "loop.usm");
    top.add_parameter("x", "foo.a");
    ModelEvaluator evaluator(top, &files);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(report.problems.front().kind == expr::ErrorKind::Cycle);
    CHECK(mentions(report, "in submodel 'foo'"));
    CHECK(!shows_an_id(report));
}

// ---- messages show names, never ids ----

TEST(an_unresolved_submodel_is_reported_by_name) {
    Files files;
    files.entries["leg.usm"] = {nullptr, nullptr, "file not found"};
    Document top;
    const Uuid foo = add_sub(top, "foo", "leg.usm");
    top.add_parameter("x", id(foo) + "." + id(Uuid::generate()));
    ModelEvaluator evaluator(top, &files);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(mentions(report, "submodel 'foo' is unresolved (file not found)"));
    CHECK(!shows_an_id(report));
}

TEST(without_a_source_a_submodel_cannot_be_read) {
    Document top;
    add_sub(top, "foo", "leg.usm");
    top.add_parameter("x", "foo.h");
    ModelEvaluator evaluator(top);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(mentions(report, "submodel 'foo' is unresolved"));
}

TEST(an_unknown_name_in_a_child_names_the_child_and_its_file) {
    Files files;
    files.entries["leg.usm"] = {make_leg().document, nullptr, ""};
    Document top;
    add_sub(top, "foo", "leg.usm");
    top.add_parameter("x", "foo.nothing");
    ModelEvaluator evaluator(top, &files);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(mentions(report, "in submodel 'foo' (leg.usm): unknown name 'nothing'"));
}

TEST(a_field_a_shape_does_not_have_is_reported_with_names) {
    Files files;
    const Leg leg = make_leg();
    files.entries["leg.usm"] = {leg.document, nullptr, ""};
    Document top;
    const Uuid foo = add_sub(top, "foo", "leg.usm");
    top.add_parameter("x", id(foo) + "." + id(leg.b) + ".radius");
    ModelEvaluator evaluator(top, &files);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(mentions(report, "in submodel 'foo' (leg.usm): 'b' has no field 'radius'"));
    CHECK(!shows_an_id(report));
}

TEST(a_submodel_alone_is_not_a_scalar_and_is_shown_by_name) {
    Files files;
    files.entries["leg.usm"] = {make_leg().document, nullptr, ""};
    Document top;
    const Uuid foo = add_sub(top, "foo", "leg.usm");
    top.add_parameter("x", id(foo) + " + 1");
    ModelEvaluator evaluator(top, &files);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(mentions(report, "'foo' is not a scalar parameter"));
    CHECK(!shows_an_id(report));
}

TEST(a_parameter_has_no_fields_even_inside_a_child) {
    Files files;
    files.entries["leg.usm"] = {make_leg().document, nullptr, ""};
    Document top;
    add_sub(top, "foo", "leg.usm");
    top.add_parameter("x", "foo.h.extra");
    ModelEvaluator evaluator(top, &files);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(mentions(report, "'h' has no fields"));
}

TEST(a_deleted_entity_in_a_child_is_reported_by_its_old_name) {
    Files files;
    const Leg leg = make_leg();
    files.entries["leg.usm"] = {leg.document, nullptr, ""};
    Document top;
    const Uuid foo = add_sub(top, "foo", "leg.usm");
    top.add_parameter("x", id(foo) + "." + id(leg.h));
    leg.document->remove_entity(leg.h);
    ModelEvaluator evaluator(top, &files);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(mentions(report, "deleted entity 'h'"));
    CHECK(!shows_an_id(report));
}

TEST(an_unknown_identity_is_reported_without_showing_it) {
    Document top;
    top.add_parameter("x", id(Uuid::generate()) + " + 1");
    ModelEvaluator evaluator(top);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(mentions(report, "no entity with identity"));
    CHECK(!shows_an_id(report));
}

// ---- the lexer ----

TEST(an_identity_path_with_several_identities_is_one_identifier) {
    const auto tokens = expr::tokenize("@a1.@b2 + 1");
    CHECK(tokens.size() == 4);
    CHECK(tokens[0].type == expr::TokenType::Identifier);
    CHECK(tokens[0].text == "@a1.@b2");
    CHECK(tokens[1].type == expr::TokenType::Plus);
}

TEST(a_name_followed_by_an_identity_is_one_identifier) {
    const auto tokens = expr::tokenize("leg.@b2.width");
    CHECK(tokens.size() == 2);
    CHECK(tokens[0].text == "leg.@b2.width");
}

TEST(a_dangling_dot_after_an_identity_is_still_an_error) {
    bool caught = false;
    try {
        (void)expr::tokenize("@a1.");
    } catch (const expr::Error& error) {
        caught = error.kind() == expr::ErrorKind::Parse;
    }
    CHECK(caught);
}
