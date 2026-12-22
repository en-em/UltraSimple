#include <initializer_list>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#include "core/child_source.hpp"
#include "core/document.hpp"
#include "core/evaluator.hpp"
#include "core/reference.hpp"
#include "core/shape.hpp"
#include "core/submodel.hpp"
#include "expr/error.hpp"
#include "test_framework.hpp"

using namespace ultrasimple;
using core::ChildSource;
using core::Document;
using core::InstanceChain;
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

// A model with the plain number k = 4, y = k * 2 and a box b of size (2, 3, 4).
struct Child {
    std::shared_ptr<Document> document;
    Uuid k;
    Uuid y;
    Uuid b;
};

Child make_child() {
    Child child;
    child.document = std::make_shared<Document>();
    child.k = child.document->add_parameter("k", "4");
    child.y = child.document->add_parameter("y", "k * 2");
    const Uuid origin = child.document->resolve_or_throw("origin");
    child.b = child.document->add_shape("b", PrimitiveType::Box, origin);
    child.document->shape(child.b)->set_dimensions({"2", "3", "4"});
    return child;
}

// Three levels: the files that the top model loads hold mid.usm, which has the
// instance `inner` of a Child and the parameter z = inner.k * 2.
struct Nest {
    Files files;
    Child inner;
    std::shared_ptr<Document> mid;
    std::shared_ptr<Files> mid_files;
    Uuid inner_instance;
};

Uuid add_sub(Document& document, const std::string& name, const std::string& path) {
    return document.add_submodel(name, path, document.resolve_or_throw("origin"));
}

void build_nest(Nest& nest) {
    nest.inner = make_child();
    nest.mid = std::make_shared<Document>();
    nest.inner_instance = add_sub(*nest.mid, "inner", "inner.usm");
    nest.mid->add_parameter("z", "inner.k * 2");
    nest.mid_files = std::make_shared<Files>();
    nest.mid_files->entries["inner.usm"] = {nest.inner.document, nullptr, ""};
    nest.files.entries["mid.usm"] = {nest.mid, nest.mid_files, ""};
}

// Removes z from mid, so that mid can lose or not load its instance.
void drop_z(Nest& nest) {
    nest.mid->remove_entity(nest.mid->resolve_or_throw("z"));
}

// A target made of the ids of instances, then an entity, and optionally a field
// name after them.
core::Reference target_of(std::initializer_list<Uuid> ids, const char* field = nullptr) {
    std::vector<core::Reference::Segment> segments;
    for (const Uuid& id : ids) {
        segments.push_back(core::Reference::Segment::make_identity(id));
    }
    if (field != nullptr) {
        segments.push_back(core::Reference::Segment::make_name(field));
    }
    return core::Reference::from_segments(std::move(segments));
}

bool mentions(const core::EvaluationReport& report, const std::string& text) {
    for (const auto& problem : report.problems) {
        if (problem.message.find(text) != std::string::npos) {
            return true;
        }
    }
    return false;
}

}  // namespace

// ---- what an override changes ----

TEST(an_override_changes_the_target_and_its_dependents_in_that_instance_only) {
    Files files;
    const Child child = make_child();
    files.entries["c.usm"] = {child.document, nullptr, ""};
    Document top;
    const Uuid a = add_sub(top, "a", "c.usm");
    add_sub(top, "b", "c.usm");
    top.submodel(a)->set_override(target_of({child.k}), "k", "10");
    const Uuid ra = top.add_parameter("ra", "a.y");
    const Uuid rb = top.add_parameter("rb", "b.y");
    ModelEvaluator evaluator(top, &files);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(ra).value(), 20.0, 1e-12);
    CHECK_NEAR(evaluator.parameter_value(rb).value(), 8.0, 1e-12);
}

TEST(an_override_can_use_a_parameter_of_the_container) {
    Files files;
    const Child child = make_child();
    files.entries["c.usm"] = {child.document, nullptr, ""};
    Document top;
    const Uuid foo = add_sub(top, "foo", "c.usm");
    top.add_parameter("p", "5");
    top.submodel(foo)->set_override(target_of({child.k}), "k", "p + 1");
    const Uuid x = top.add_parameter("x", "foo.y");
    ModelEvaluator evaluator(top, &files);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(x).value(), 12.0, 1e-12);
}

TEST(an_override_can_read_another_instance) {
    Files files;
    const Child child = make_child();
    files.entries["c.usm"] = {child.document, nullptr, ""};
    Document top;
    const Uuid a = add_sub(top, "a", "c.usm");
    add_sub(top, "b", "c.usm");
    top.submodel(a)->set_override(target_of({child.k}), "k", "b.k * 3");
    const Uuid ra = top.add_parameter("ra", "a.y");
    ModelEvaluator evaluator(top, &files);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(ra).value(), 24.0, 1e-12);
}

TEST(a_dimension_of_a_shape_can_be_overridden) {
    Files files;
    const Child child = make_child();
    files.entries["c.usm"] = {child.document, nullptr, ""};
    Document top;
    const Uuid foo = add_sub(top, "foo", "c.usm");
    top.add_parameter("p", "5");
    top.submodel(foo)->set_override(target_of({child.b}, "width"), "b.width", "p * 2");
    const Uuid w = top.add_parameter("w", "foo.b.width");
    const Uuid d = top.add_parameter("d", "foo.b.depth");
    ModelEvaluator evaluator(top, &files);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(w).value(), 10.0, 1e-12);
    CHECK_NEAR(evaluator.parameter_value(d).value(), 4.0, 1e-12);
}

// ---- cycles across models (D54) ----

TEST(an_override_makes_a_dependent_follow_the_new_value) {
    Files files;
    auto child = std::make_shared<Document>();
    const Uuid w = child->add_parameter("w", "4");
    child->add_parameter("height", "w");
    files.entries["c.usm"] = {child, nullptr, ""};
    Document top;
    const Uuid foo = add_sub(top, "foo", "c.usm");
    top.submodel(foo)->set_override(target_of({w}), "w", "42");
    const Uuid x = top.add_parameter("x", "foo.height");
    ModelEvaluator evaluator(top, &files);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(x).value(), 42.0, 1e-12);
}

TEST(an_override_that_reads_its_own_dependent_is_a_cycle_shown_with_names) {
    Files files;
    auto child = std::make_shared<Document>();
    const Uuid w = child->add_parameter("w", "4");
    child->add_parameter("height", "w");
    files.entries["c.usm"] = {child, nullptr, ""};
    Document top;
    const Uuid foo = add_sub(top, "foo", "c.usm");
    top.submodel(foo)->set_override(target_of({w}), "w", "foo.height");
    const Uuid p = top.add_parameter("p", "1");
    ModelEvaluator evaluator(top, &files);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(report.problems.front().kind == expr::ErrorKind::Cycle);
    CHECK(mentions(report, "override"));
    CHECK(mentions(report, "in submodel 'foo'"));
    CHECK(!mentions(report, "@"));
    CHECK(!evaluator.parameter_value(p).has_value());
}

// ---- any depth, and the outermost wins (D55) ----

TEST(a_grandchild_parameter_can_be_overridden_from_the_top) {
    Nest nest;
    build_nest(nest);
    Document top;
    const Uuid mid = add_sub(top, "mid", "mid.usm");
    top.submodel(mid)->set_override(target_of({nest.inner_instance, nest.inner.k}), "inner.k",
                                    "7");
    const Uuid x = top.add_parameter("x", "mid.inner.k");
    const Uuid z = top.add_parameter("z", "mid.z");
    ModelEvaluator evaluator(top, &nest.files);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(x).value(), 7.0, 1e-12);
    CHECK_NEAR(evaluator.parameter_value(z).value(), 14.0, 1e-12);
}

TEST(a_grandchild_dimension_can_be_overridden_from_the_top) {
    Nest nest;
    build_nest(nest);
    Document top;
    const Uuid mid = add_sub(top, "mid", "mid.usm");
    top.submodel(mid)->set_override(target_of({nest.inner_instance, nest.inner.b}, "width"),
                                    "inner.b.width", "9");
    const Uuid w = top.add_parameter("w", "mid.inner.b.width");
    ModelEvaluator evaluator(top, &nest.files);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(w).value(), 9.0, 1e-12);
}

TEST(an_override_made_inside_a_child_applies_when_it_is_included) {
    Nest nest;
    build_nest(nest);
    nest.mid->submodel(nest.inner_instance)->set_override(target_of({nest.inner.k}), "k", "100");
    Document top;
    add_sub(top, "mid", "mid.usm");
    const Uuid x = top.add_parameter("x", "mid.inner.k");
    ModelEvaluator evaluator(top, &nest.files);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(x).value(), 100.0, 1e-12);
}

TEST(the_outermost_override_wins_and_the_middle_model_alone_uses_its_own) {
    Nest nest;
    build_nest(nest);
    nest.mid->submodel(nest.inner_instance)->set_override(target_of({nest.inner.k}), "k", "100");
    Document top;
    const Uuid mid = add_sub(top, "mid", "mid.usm");
    top.submodel(mid)->set_override(target_of({nest.inner_instance, nest.inner.k}), "inner.k",
                                    "7");
    const Uuid x = top.add_parameter("x", "mid.inner.k");
    {
        ModelEvaluator evaluator(top, &nest.files);
        CHECK(evaluator.evaluate().ok());
        CHECK_NEAR(evaluator.parameter_value(x).value(), 7.0, 1e-12);
    }

    const Uuid probe = nest.mid->add_parameter("probe", "inner.k");
    ModelEvaluator alone(*nest.mid, nest.mid_files.get());
    CHECK(alone.evaluate().ok());
    CHECK_NEAR(alone.parameter_value(probe).value(), 100.0, 1e-12);
}

// ---- entries that do nothing ----

TEST(an_override_of_a_value_that_is_no_longer_a_plain_number_is_ignored) {
    Files files;
    auto child = std::make_shared<Document>();
    child->add_parameter("w", "2");
    const Uuid k = child->add_parameter("k", "w * 5");
    child->add_parameter("y", "k");
    files.entries["c.usm"] = {child, nullptr, ""};
    Document top;
    const Uuid foo = add_sub(top, "foo", "c.usm");
    top.submodel(foo)->set_override(target_of({k}), "k", "1");
    const Uuid x = top.add_parameter("x", "foo.y");
    ModelEvaluator evaluator(top, &files);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(x).value(), 10.0, 1e-12);
}

TEST(an_override_of_a_deleted_parameter_is_ignored) {
    Files files;
    auto child = std::make_shared<Document>();
    const Uuid k = child->add_parameter("k", "4");
    child->add_parameter("z", "1");
    files.entries["c.usm"] = {child, nullptr, ""};
    Document top;
    const Uuid foo = add_sub(top, "foo", "c.usm");
    top.submodel(foo)->set_override(target_of({k}), "k", "9");
    child->remove_entity(k);
    const Uuid x = top.add_parameter("x", "foo.z");
    ModelEvaluator evaluator(top, &files);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(x).value(), 1.0, 1e-12);
}

TEST(an_override_of_a_field_the_shape_does_not_have_is_ignored) {
    Files files;
    const Child child = make_child();
    files.entries["c.usm"] = {child.document, nullptr, ""};
    Document top;
    const Uuid foo = add_sub(top, "foo", "c.usm");
    top.submodel(foo)->set_override(target_of({child.b}, "radius"), "b.radius", "1");
    const Uuid w = top.add_parameter("w", "foo.b.width");
    ModelEvaluator evaluator(top, &files);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(w).value(), 2.0, 1e-12);
}

TEST(an_override_of_a_dimension_that_is_no_longer_a_plain_number_is_ignored) {
    Files files;
    auto child = std::make_shared<Document>();
    child->add_parameter("k", "4");
    const Uuid origin = child->resolve_or_throw("origin");
    const Uuid b = child->add_shape("b", PrimitiveType::Box, origin);
    child->shape(b)->set_dimensions({"k", "3", "4"});
    files.entries["c.usm"] = {child, nullptr, ""};
    Document top;
    const Uuid foo = add_sub(top, "foo", "c.usm");
    top.submodel(foo)->set_override(target_of({b}, "width"), "b.width", "9");
    const Uuid w = top.add_parameter("w", "foo.b.width");
    ModelEvaluator evaluator(top, &files);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(w).value(), 4.0, 1e-12);
}

TEST(an_override_below_a_deleted_instance_is_ignored) {
    Nest nest;
    build_nest(nest);
    drop_z(nest);
    Document top;
    const Uuid mid = add_sub(top, "mid", "mid.usm");
    top.submodel(mid)->set_override(target_of({nest.inner_instance, nest.inner.k}), "inner.k",
                                    "7");
    nest.mid->remove_entity(nest.inner_instance);
    const Uuid x = top.add_parameter("x", "1");
    ModelEvaluator evaluator(top, &nest.files);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(x).value(), 1.0, 1e-12);
}

TEST(entries_of_an_instance_that_cannot_be_loaded_are_ignored) {
    Files files;
    files.entries["mid.usm"] = {nullptr, nullptr, "file not found"};
    Document top;
    const Uuid mid = add_sub(top, "mid", "mid.usm");
    top.submodel(mid)->set_override(target_of({Uuid::generate(), Uuid::generate()}), "inner.k",
                                    "7");
    top.submodel(mid)->hide(target_of({Uuid::generate()}), "b");
    const Uuid x = top.add_parameter("x", "1");
    ModelEvaluator evaluator(top, &files);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(x).value(), 1.0, 1e-12);
}

TEST(entries_below_an_instance_that_cannot_be_loaded_are_ignored) {
    Nest nest;
    build_nest(nest);
    drop_z(nest);
    nest.mid_files->entries["inner.usm"] = {nullptr, nullptr, "file not found"};
    Document top;
    const Uuid mid = add_sub(top, "mid", "mid.usm");
    top.submodel(mid)->set_override(target_of({nest.inner_instance, nest.inner.k}), "inner.k",
                                    "7");
    const Uuid x = top.add_parameter("x", "1");
    ModelEvaluator evaluator(top, &nest.files);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(x).value(), 1.0, 1e-12);
}

TEST(a_hidden_shape_can_still_be_read) {
    Files files;
    const Child child = make_child();
    files.entries["c.usm"] = {child.document, nullptr, ""};
    Document top;
    const Uuid foo = add_sub(top, "foo", "c.usm");
    top.submodel(foo)->hide(target_of({child.b}), "b");
    const Uuid w = top.add_parameter("w", "foo.b.width");
    ModelEvaluator evaluator(top, &files);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(w).value(), 2.0, 1e-12);
}

// ---- instance that nothing reads ----

TEST(an_override_in_an_instance_that_nothing_reads_is_still_evaluated) {
    Files files;
    const Child child = make_child();
    files.entries["c.usm"] = {child.document, nullptr, ""};
    Document top;
    const Uuid foo = add_sub(top, "foo", "c.usm");
    top.submodel(foo)->set_override(target_of({child.k}), "k", "nothing_here");
    const Uuid p = top.add_parameter("p", "1");
    ModelEvaluator evaluator(top, &files);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(mentions(report, "unknown name 'nothing_here'"));
    CHECK(!evaluator.parameter_value(p).has_value());
}

TEST(an_override_that_does_not_parse_is_reported) {
    Files files;
    const Child child = make_child();
    files.entries["c.usm"] = {child.document, nullptr, ""};
    Document top;
    const Uuid foo = add_sub(top, "foo", "c.usm");
    top.submodel(foo)->set_override(target_of({child.k}), "k", "2 +");
    top.add_parameter("p", "1");
    ModelEvaluator evaluator(top, &files);
    const auto report = evaluator.evaluate();
    CHECK(!report.ok());
    CHECK(report.problems.front().kind == expr::ErrorKind::Parse);
    CHECK(mentions(report, "override"));
}

// ---- values inside an instance ----

TEST(values_can_be_read_inside_an_instance) {
    Files files;
    const Child child = make_child();
    files.entries["c.usm"] = {child.document, nullptr, ""};
    Document top;
    const Uuid a = add_sub(top, "a", "c.usm");
    const Uuid b = add_sub(top, "b", "c.usm");
    top.submodel(a)->set_override(target_of({child.k}), "k", "10");
    top.submodel(a)->set_override(target_of({child.b}, "depth"), "b.depth", "8");
    ModelEvaluator evaluator(top, &files);
    CHECK(evaluator.evaluate().ok());
    CHECK_NEAR(evaluator.parameter_value(InstanceChain{a}, child.k).value(), 10.0, 1e-12);
    CHECK_NEAR(evaluator.parameter_value(InstanceChain{a}, child.y).value(), 20.0, 1e-12);
    CHECK_NEAR(evaluator.parameter_value(InstanceChain{b}, child.k).value(), 4.0, 1e-12);
    CHECK_NEAR(evaluator.dimension_value(InstanceChain{a}, child.b, 2).value(), 8.0, 1e-12);
    CHECK_NEAR(evaluator.dimension_value(InstanceChain{b}, child.b, 2).value(), 4.0, 1e-12);
    CHECK_NEAR(evaluator.dimension_value(InstanceChain{a}, child.b, 0).value(), 2.0, 1e-12);
    CHECK(!evaluator.parameter_value(InstanceChain{Uuid::generate()}, child.k).has_value());
}

TEST(values_can_be_read_two_levels_down) {
    Nest nest;
    build_nest(nest);
    Document top;
    const Uuid mid = add_sub(top, "mid", "mid.usm");
    top.submodel(mid)->set_override(target_of({nest.inner_instance, nest.inner.k}), "inner.k",
                                    "7");
    ModelEvaluator evaluator(top, &nest.files);
    CHECK(evaluator.evaluate().ok());
    const InstanceChain chain{mid, nest.inner_instance};
    CHECK_NEAR(evaluator.parameter_value(chain, nest.inner.k).value(), 7.0, 1e-12);
    CHECK_NEAR(evaluator.parameter_value(chain, nest.inner.y).value(), 14.0, 1e-12);
    CHECK_NEAR(evaluator.dimension_value(chain, nest.inner.b, 1).value(), 3.0, 1e-12);
}
