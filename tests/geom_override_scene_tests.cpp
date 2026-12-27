#include <filesystem>
#include <string>
#include <system_error>

#include "cmd/session.hpp"
#include "core/document.hpp"
#include "core/evaluator.hpp"
#include "geom/scene.hpp"
#include "io/snapshot.hpp"
#include "test_framework.hpp"

using namespace ultrasimple;
using cmd::Outcome;
using cmd::Session;

namespace {

void ok(Session& session, const std::string& line) {
    const Outcome outcome = session.execute_line(line);
    if (!outcome.ok) {
        test::report_failure(__FILE__, __LINE__, "'" + line + "' failed: " + outcome.message);
    }
}

struct TempDir {
    std::filesystem::path path;

    explicit TempDir(const std::string& name)
        : path(std::filesystem::temp_directory_path() / name) {
        std::error_code error;
        std::filesystem::remove_all(path, error);
        std::filesystem::create_directories(path);
    }
    TempDir(const TempDir&) = delete;
    TempDir& operator=(const TempDir&) = delete;
    ~TempDir() {
        std::error_code error;
        std::filesystem::remove_all(path, error);
    }
};

// The scene the window shows: built from a copy of the session's model, with the
// session's source of child files, as app::SessionEditor does.
geom::SceneResult scene_of(const Session& session) {
    io::LoadResult copy = io::build_document(io::snapshot(session.document()));
    core::ModelEvaluator evaluator(copy.document, session.child_source());
    CHECK(evaluator.evaluate().ok());
    return geom::build_scene(copy.document, evaluator, std::filesystem::absolute(session.file()),
                             session.child_source());
}

const geom::SceneShape* find(const geom::SceneResult& result, const std::string& path) {
    for (const geom::SceneShape& shape : result.scene.shapes) {
        if (shape.path == path) {
            return &shape;
        }
    }
    return nullptr;
}

// The height of the shape's own origin in the world; -1000 if there is no such shape.
double height_of(const geom::SceneResult& result, const std::string& path) {
    const geom::SceneShape* shape = find(result, path);
    CHECK(shape != nullptr);
    return shape == nullptr ? -1000.0 : shape->world.transform_point({0, 0, 0}).y;
}

// leg.usm: h = 3 and a box b that sits h above the origin.
void make_leg(const std::filesystem::path& dir) {
    Session leg(core::Document(), dir / "leg.usm");
    ok(leg, "param h = 3");
    ok(leg, "box b position=(0, h, 0)");
    ok(leg, "save");
}

Session make_main(const std::filesystem::path& dir) {
    Session session(core::Document(), dir / "main.usm");
    ok(session, "sub leg");
    ok(session, "save");
    return session;
}

}  // namespace

TEST(set_inside_a_submodel_shows_in_the_scene_before_save) {
    TempDir dir("ultrasimple_scene_set_inside");
    make_leg(dir.path);
    Session session = make_main(dir.path);
    CHECK_NEAR(height_of(scene_of(session), "leg/b"), 3.0, 1e-9);

    ok(session, "set leg.h = 7");
    CHECK(session.dirty());
    CHECK_NEAR(height_of(scene_of(session), "leg/b"), 7.0, 1e-9);

    ok(session, "undo");
    CHECK_NEAR(height_of(scene_of(session), "leg/b"), 3.0, 1e-9);
}

TEST(set_bang_and_unset_bang_change_the_scene) {
    TempDir dir("ultrasimple_scene_override");
    make_leg(dir.path);
    Session session = make_main(dir.path);

    ok(session, "set! leg.h = 9");
    CHECK_NEAR(height_of(scene_of(session), "leg/b"), 9.0, 1e-9);

    ok(session, "unset! leg.h");
    CHECK_NEAR(height_of(scene_of(session), "leg/b"), 3.0, 1e-9);
}

TEST(hide_and_show_change_the_scene) {
    TempDir dir("ultrasimple_scene_hide");
    make_leg(dir.path);
    Session session = make_main(dir.path);
    const std::size_t total = scene_of(session).scene.shape_total;

    ok(session, "hide leg.b");
    const geom::SceneResult hidden = scene_of(session);
    CHECK(find(hidden, "leg/b") == nullptr);
    CHECK(hidden.scene.shapes.empty());
    CHECK(hidden.scene.shape_total + 1 == total);
    CHECK(hidden.warnings.empty());

    ok(session, "show leg.b");
    CHECK(find(scene_of(session), "leg/b") != nullptr);
}

TEST(overrides_and_hides_reach_a_grandchild_in_the_scene) {
    TempDir dir("ultrasimple_scene_three_levels");
    {
        Session inner(core::Document(), dir.path / "inner.usm");
        ok(inner, "param k = 3");
        ok(inner, "box b position=(0, k, 0)");
        ok(inner, "save");
    }
    {
        Session mid(core::Document(), dir.path / "mid.usm");
        ok(mid, "sub inner");
        ok(mid, "save");
    }
    Session top(core::Document(), dir.path / "top.usm");
    ok(top, "sub mid");
    ok(top, "save");
    CHECK_NEAR(height_of(scene_of(top), "mid/inner/b"), 3.0, 1e-9);

    ok(top, "set! mid.inner.k = 5");
    CHECK_NEAR(height_of(scene_of(top), "mid/inner/b"), 5.0, 1e-9);

    ok(top, "hide mid.inner.b");
    CHECK(find(scene_of(top), "mid/inner/b") == nullptr);
    ok(top, "show mid.inner.b");
    CHECK(find(scene_of(top), "mid/inner/b") != nullptr);
}

TEST(the_outermost_override_wins_in_the_scene) {
    TempDir dir("ultrasimple_scene_outermost");
    {
        Session inner(core::Document(), dir.path / "inner.usm");
        ok(inner, "param k = 3");
        ok(inner, "box b position=(0, k, 0)");
        ok(inner, "save");
    }
    {
        Session mid(core::Document(), dir.path / "mid.usm");
        ok(mid, "sub inner");
        ok(mid, "set! inner.k = 9");
        ok(mid, "save");
    }
    Session top(core::Document(), dir.path / "top.usm");
    ok(top, "sub mid");
    ok(top, "save");
    CHECK_NEAR(height_of(scene_of(top), "mid/inner/b"), 9.0, 1e-9);

    ok(top, "set! mid.inner.k = 7");
    CHECK_NEAR(height_of(scene_of(top), "mid/inner/b"), 7.0, 1e-9);
}

TEST(the_empty_chain_reads_the_same_numbers_as_the_accessors_without_a_chain) {
    TempDir dir("ultrasimple_scene_empty_chain");
    make_leg(dir.path);
    Session session = make_main(dir.path);
    ok(session, "cs up shift=(1, 2, 3) rotate=(0, 0, 0)");
    ok(session, "box top position=(4, 5, 6)");

    io::LoadResult copy = io::build_document(io::snapshot(session.document()));
    core::ModelEvaluator evaluator(copy.document, session.child_source());
    CHECK(evaluator.evaluate().ok());
    const core::InstanceChain none;

    const core::Uuid up = copy.document.resolve_or_throw("up");
    const core::Uuid top = copy.document.resolve_or_throw("top");
    for (std::size_t axis = 0; axis < 3; ++axis) {
        CHECK(evaluator.shift_value(none, up, axis).has_value());
        CHECK(evaluator.shift_value(none, up, axis) == evaluator.shift_value(up, axis));
        CHECK(evaluator.rotate_value(none, up, axis) == evaluator.rotate_value(up, axis));
        CHECK(evaluator.position_value(none, top, axis).has_value());
        CHECK(evaluator.position_value(none, top, axis) == evaluator.position_value(top, axis));
    }
}
