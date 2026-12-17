#include <filesystem>
#include <string>
#include <vector>

#include "core/document.hpp"
#include "core/evaluator.hpp"
#include "core/shape.hpp"
#include "geom/scene.hpp"
#include "io/file_util.hpp"
#include "io/json_format.hpp"
#include "io/snapshot.hpp"
#include "test_framework.hpp"

using ultrasimple::core::Document;
using ultrasimple::core::ModelEvaluator;
using ultrasimple::core::PrimitiveType;
using ultrasimple::core::Uuid;
using ultrasimple::geom::build_scene;
using ultrasimple::geom::Scene;
using ultrasimple::geom::SceneResult;
using ultrasimple::geom::SceneShape;

namespace fs = std::filesystem;

namespace {

fs::path fresh_folder(const std::string& name) {
    const fs::path folder = fs::temp_directory_path() / "ultrasimple_submodel_scene_tests" / name;
    fs::remove_all(folder);
    fs::create_directories(folder);
    return folder;
}

void save(const Document& document, const fs::path& file) {
    fs::create_directories(file.parent_path());
    ultrasimple::io::write_text_file_atomic(
        file, ultrasimple::io::to_json_text(ultrasimple::io::snapshot(document)));
}

Uuid origin_of(const Document& document) { return document.resolve_or_throw("origin"); }

Uuid add_system(Document& document, const std::string& name, const Uuid& parent,
                std::vector<std::string> shift) {
    const Uuid id = document.add_coordinate_system(name, parent);
    document.coordinate_system(id)->set_shift(std::move(shift));
    document.coordinate_system(id)->set_rotate({"0", "0", "0"});
    return id;
}

Uuid add_box(Document& document, const std::string& name, const Uuid& system) {
    const Uuid id = document.add_shape(name, PrimitiveType::Box, system);
    document.shape(id)->set_dimensions({"1", "1", "1"});
    document.shape(id)->set_position({"0", "0", "0"});
    return id;
}

const SceneShape* find(const Scene& scene, const std::string& path) {
    for (const SceneShape& shape : scene.shapes) {
        if (shape.path == path) {
            return &shape;
        }
    }
    return nullptr;
}

bool has_warning(const SceneResult& result, const std::string& text) {
    for (const std::string& warning : result.warnings) {
        if (warning.find(text) != std::string::npos) {
            return true;
        }
    }
    return false;
}

SceneResult build(Document& document, const fs::path& file) {
    ModelEvaluator evaluator(document);
    CHECK(evaluator.evaluate().ok());
    return build_scene(document, evaluator, file);
}

}  // namespace

TEST(two_instances_of_one_file_give_two_independent_sets_of_shapes) {
    const fs::path folder = fresh_folder("two_instances");
    Document child;
    add_box(child, "foot", origin_of(child));
    save(child, folder / "child.usm");

    Document container;
    const Uuid left = add_system(container, "left", origin_of(container), {"10", "0", "0"});
    const Uuid right = add_system(container, "right", origin_of(container), {"20", "0", "0"});
    container.add_submodel("leg1", "child.usm", left);
    container.add_submodel("leg2", "child.usm", right);

    const SceneResult result = build(container, folder / "main.usm");
    CHECK(result.warnings.empty());
    CHECK(result.scene.shapes.size() == 2);
    const SceneShape* first = find(result.scene, "leg1/foot");
    const SceneShape* second = find(result.scene, "leg2/foot");
    CHECK(first != nullptr);
    CHECK(second != nullptr);
    if (first == nullptr || second == nullptr) {
        return;
    }
    CHECK_NEAR(first->world.transform_point({0, 0, 0}).x, 10.0, 1e-9);
    CHECK_NEAR(second->world.transform_point({0, 0, 0}).x, 20.0, 1e-9);
    CHECK(first->name == "foot");
}

TEST(own_shapes_and_submodel_shapes_appear_together) {
    const fs::path folder = fresh_folder("own_and_child");
    Document child;
    add_box(child, "foot", origin_of(child));
    save(child, folder / "child.usm");

    Document container;
    add_box(container, "body", origin_of(container));
    const Uuid system = add_system(container, "at", origin_of(container), {"0", "5", "0"});
    container.add_submodel("leg", "child.usm", system);

    const SceneResult result = build(container, folder / "main.usm");
    CHECK(result.scene.shapes.size() == 2);
    CHECK(find(result.scene, "body") != nullptr);
    const SceneShape* foot = find(result.scene, "leg/foot");
    CHECK(foot != nullptr);
    if (foot != nullptr) {
        CHECK_NEAR(foot->world.transform_point({0, 0, 0}).y, 5.0, 1e-9);
    }
}

TEST(nested_submodels_compose_and_paths_are_relative_to_each_files_folder) {
    const fs::path folder = fresh_folder("nested");
    Document inner;
    add_box(inner, "b", origin_of(inner));
    save(inner, folder / "parts" / "inner.usm");

    Document middle;
    const Uuid shifted = add_system(middle, "m", origin_of(middle), {"5", "0", "0"});
    middle.add_submodel("in", "inner.usm", shifted);
    save(middle, folder / "parts" / "mid.usm");

    Document container;
    const Uuid far = add_system(container, "c", origin_of(container), {"100", "0", "0"});
    container.add_submodel("mid", "parts/mid.usm", far);

    const SceneResult result = build(container, folder / "main.usm");
    CHECK(result.warnings.empty());
    CHECK(result.scene.shapes.size() == 1);
    const SceneShape* shape = find(result.scene, "mid/in/b");
    CHECK(shape != nullptr);
    if (shape != nullptr) {
        CHECK_NEAR(shape->world.transform_point({0, 0, 0}).x, 105.0, 1e-9);
    }
}

TEST(a_missing_file_is_unresolved_and_the_rest_is_still_drawn) {
    const fs::path folder = fresh_folder("missing");
    Document container;
    add_box(container, "keep", origin_of(container));
    container.add_submodel("leg", "missing.usm", origin_of(container));

    const SceneResult result = build(container, folder / "main.usm");
    CHECK(result.scene.shapes.size() == 1);
    CHECK(has_warning(result, "submodel 'leg'"));
    CHECK(has_warning(result, "missing.usm"));
}

TEST(a_file_that_is_not_a_model_is_unresolved) {
    const fs::path folder = fresh_folder("invalid");
    ultrasimple::io::write_text_file_atomic(folder / "bad.usm", "this is not json");
    Document container;
    add_box(container, "keep", origin_of(container));
    container.add_submodel("leg", "bad.usm", origin_of(container));

    const SceneResult result = build(container, folder / "main.usm");
    CHECK(result.scene.shapes.size() == 1);
    CHECK(has_warning(result, "submodel 'leg'"));
}

TEST(a_child_that_does_not_evaluate_is_unresolved) {
    const fs::path folder = fresh_folder("no_evaluation");
    Document child;
    const Uuid id = child.add_shape("foot", PrimitiveType::Box, origin_of(child));
    child.shape(id)->set_dimensions({"nonexistent", "1", "1"});
    save(child, folder / "child.usm");

    Document container;
    container.add_submodel("leg", "child.usm", origin_of(container));

    const SceneResult result = build(container, folder / "main.usm");
    CHECK(result.scene.shapes.empty());
    CHECK(has_warning(result, "submodel 'leg'"));
    CHECK(has_warning(result, "does not evaluate"));
}

TEST(an_include_cycle_ends_where_it_comes_back_to_a_file_being_included) {
    const fs::path folder = fresh_folder("cycle");
    Document a;
    add_box(a, "a_box", origin_of(a));
    a.add_submodel("b", "b.usm", origin_of(a));
    save(a, folder / "a.usm");

    Document b;
    add_box(b, "b_box", origin_of(b));
    b.add_submodel("a", "a.usm", origin_of(b));
    save(b, folder / "b.usm");

    const SceneResult result = build(a, folder / "a.usm");
    CHECK(result.scene.shapes.size() == 2);
    CHECK(find(result.scene, "a_box") != nullptr);
    CHECK(find(result.scene, "b/b_box") != nullptr);
    CHECK(has_warning(result, "submodel 'b/a'"));
}

TEST(a_file_that_includes_itself_is_unresolved) {
    const fs::path folder = fresh_folder("self");
    Document a;
    add_box(a, "a_box", origin_of(a));
    a.add_submodel("me", "a.usm", origin_of(a));
    save(a, folder / "a.usm");

    const SceneResult result = build(a, folder / "a.usm");
    CHECK(result.scene.shapes.size() == 1);
    CHECK(has_warning(result, "submodel 'me'"));
}

TEST(the_variant_without_a_file_leaves_submodels_out) {
    const fs::path folder = fresh_folder("without_file");
    Document child;
    add_box(child, "foot", origin_of(child));
    save(child, folder / "child.usm");

    Document container;
    add_box(container, "body", origin_of(container));
    container.add_submodel("leg", "child.usm", origin_of(container));
    ModelEvaluator evaluator(container);
    CHECK(evaluator.evaluate().ok());

    const SceneResult result = build_scene(container, evaluator);
    CHECK(result.scene.shapes.size() == 1);
    CHECK(result.warnings.empty());
}
