#include <filesystem>
#include <string>
#include <system_error>

#include "cmd/file_child_source.hpp"
#include "cmd/session.hpp"
#include "core/evaluator.hpp"
#include "geom/scene.hpp"
#include "io/file_util.hpp"
#include "io/json_format.hpp"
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

}  // namespace

TEST(the_scene_of_a_model_that_reads_from_a_submodel_is_built) {
    TempDir dir("ultrasimple_nested_scene_top");
    {
        Session leg(core::Document(), dir.path / "leg.usm");
        ok(leg, "param h = 3");
        ok(leg, "box b size=(2, 3, 4)");
        ok(leg, "save");
    }
    const std::filesystem::path main_file = dir.path / "main.usm";
    {
        Session main_session(core::Document(), main_file);
        ok(main_session, "save");
        ok(main_session, "sub leg");
        ok(main_session, "box top size=(leg.b.width, leg.h, 1)");
        ok(main_session, "save");
    }

    io::LoadResult loaded =
        io::build_document(io::parse_json_text(io::read_text_file(main_file)));
    cmd::FileChildSource children(main_file);
    core::ModelEvaluator evaluator(loaded.document, &children);
    const core::EvaluationReport report = evaluator.evaluate();
    CHECK(report.ok());

    const geom::SceneResult result =
        geom::build_scene(loaded.document, evaluator, main_file, &children);
    CHECK(result.warnings.empty());
    CHECK(result.scene.shapes.size() == 2);
}

TEST(the_scene_includes_a_child_that_reads_from_its_own_submodel) {
    TempDir dir("ultrasimple_nested_scene_levels");
    {
        Session inner(core::Document(), dir.path / "inner.usm");
        ok(inner, "param k = 5");
        ok(inner, "save");
    }
    {
        Session mid(core::Document(), dir.path / "mid.usm");
        ok(mid, "sub inner");
        ok(mid, "box m size=(inner.k, 1, 1)");
        ok(mid, "save");
    }
    const std::filesystem::path main_file = dir.path / "main.usm";
    {
        Session main_session(core::Document(), main_file);
        ok(main_session, "save");
        ok(main_session, "sub mid");
        ok(main_session, "save");
    }

    io::LoadResult loaded =
        io::build_document(io::parse_json_text(io::read_text_file(main_file)));
    cmd::FileChildSource children(main_file);
    core::ModelEvaluator evaluator(loaded.document, &children);
    CHECK(evaluator.evaluate().ok());

    const geom::SceneResult result =
        geom::build_scene(loaded.document, evaluator, main_file, &children);
    CHECK(result.warnings.empty());
    CHECK(result.scene.shapes.size() == 1);
    if (result.scene.shapes.size() == 1) {
        CHECK(result.scene.shapes.front().path == "mid/m");
    }
}
