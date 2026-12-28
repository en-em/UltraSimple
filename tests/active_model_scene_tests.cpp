#include <filesystem>
#include <string>
#include <system_error>

#include "cmd/session.hpp"
#include "core/child_source.hpp"
#include "core/document.hpp"
#include "test_framework.hpp"

using namespace ultrasimple;
using cmd::Outcome;
using cmd::Session;

namespace {

Outcome ok(Session& session, const std::string& line) {
    Outcome outcome = session.execute_line(line);
    if (!outcome.ok) {
        test::report_failure(__FILE__, __LINE__, "'" + line + "' failed: " + outcome.message);
    }
    return outcome;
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

// a.usm and b.usm: one box each.
void make_leaf(const std::filesystem::path& dir, const std::string& name) {
    Session leaf{core::Document{}, dir / (name + ".usm")};
    ok(leaf, "box shape size=(1, 2, 3)");
    ok(leaf, "save");
}

// main.usm: instances a and b, in that order.
Session make_main(const std::filesystem::path& dir) {
    Session session{core::Document{}, dir / "main.usm"};
    ok(session, "sub a");
    ok(session, "sub b");
    ok(session, "save");
    return session;
}

// True if the viewed model's source loads the instance `name` of the viewed model.
bool viewed_source_loads(const Session& session, const std::string& name) {
    const core::Document& viewed = session.document();
    const std::optional<core::Uuid> id = viewed.resolve(name);
    if (!id.has_value() || viewed.submodel(*id) == nullptr || session.viewed_child_source() == nullptr) {
        return false;
    }
    return session.viewed_child_source()->load(*viewed.submodel(*id)).ok();
}

}  // namespace

TEST(the_viewed_source_loads_every_instance_whichever_model_is_active) {
    TempDir dir{"ultrasimple_active_scene"};
    make_leaf(dir.path, "a");
    make_leaf(dir.path, "b");
    Session session = make_main(dir.path);
    CHECK(viewed_source_loads(session, "a"));
    CHECK(viewed_source_loads(session, "b"));

    ok(session, "edit a");
    CHECK(viewed_source_loads(session, "a"));
    CHECK(viewed_source_loads(session, "b"));

    ok(session, "edit b");
    CHECK(viewed_source_loads(session, "a"));
    CHECK(viewed_source_loads(session, "b"));

    ok(session, "edit");
    CHECK(viewed_source_loads(session, "a"));
    CHECK(viewed_source_loads(session, "b"));
}

TEST(the_active_source_is_tied_to_the_active_model) {
    TempDir dir{"ultrasimple_active_scene_tied"};
    make_leaf(dir.path, "a");
    make_leaf(dir.path, "b");
    Session session = make_main(dir.path);

    ok(session, "edit a");
    CHECK(session.child_source() != nullptr);
    CHECK(session.viewed_child_source() != nullptr);
    CHECK(session.child_source() != session.viewed_child_source());

    ok(session, "edit");
    CHECK(session.child_source() != nullptr);
}
