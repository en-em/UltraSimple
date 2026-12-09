#include <filesystem>
#include <string>
#include <utility>

#include "cmd/session.hpp"
#include "core/expression_text.hpp"
#include "test_framework.hpp"

using namespace ultrasimple;
using cmd::Outcome;
using cmd::Session;

namespace {

Session make_session(cmd::NamePrefixes prefixes = {}) {
    return Session(core::Document(), std::filesystem::path(), std::move(prefixes));
}

Outcome ok(Session& session, const std::string& line) {
    Outcome outcome = session.execute_line(line);
    if (!outcome.ok) {
        test::report_failure(__FILE__, __LINE__, "'" + line + "' failed: " + outcome.message);
    }
    return outcome;
}

Outcome bad(Session& session, const std::string& line) {
    Outcome outcome = session.execute_line(line);
    if (outcome.ok) {
        test::report_failure(__FILE__, __LINE__, "'" + line + "' should have failed");
    }
    return outcome;
}

std::string shown(const Session& session, const std::string& text) {
    return core::to_display_form(session.document(), text).text;
}

const core::Shape* shape_named(const Session& session, const std::string& name) {
    const auto id = session.document().resolve(name);
    return id.has_value() ? session.document().shape(*id) : nullptr;
}

const core::Parameter* parameter_named(const Session& session, const std::string& name) {
    const auto id = session.document().resolve(name);
    return id.has_value() ? session.document().parameter(*id) : nullptr;
}

const core::CoordinateSystem* system_named(const Session& session, const std::string& name) {
    const auto id = session.document().resolve(name);
    return id.has_value() ? session.document().coordinate_system(*id) : nullptr;
}

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

}  // namespace

// ---- parameters ----

TEST(session_creates_named_and_anonymous_parameters) {
    Session session = make_session();
    ok(session, "param w = 2.5");
    ok(session, "param = w * 2");
    CHECK(session.document().parameter_count() == 2);
    const core::Parameter* first = parameter_named(session, "w");
    const core::Parameter* second = parameter_named(session, "param1");
    CHECK(first != nullptr);
    CHECK(second != nullptr);
    if (second != nullptr) {
        CHECK(shown(session, second->source()) == "w * 2");
    }
}

TEST(session_refuses_an_unknown_name_in_an_expression) {
    Session session = make_session();
    bad(session, "param a = nothing + 1");
    CHECK(session.document().parameter_count() == 0);
    CHECK(!session.can_undo());
}

TEST(session_refuses_a_name_that_is_already_used) {
    Session session = make_session();
    ok(session, "param w = 1");
    bad(session, "param w = 2");
    bad(session, "box w");
    bad(session, "cs origin");
    CHECK(session.document().parameter_count() == 1);
    CHECK(session.document().shape_count() == 0);
}

TEST(session_uses_the_lowest_free_automatic_name) {
    Session session = make_session();
    ok(session, "box");
    ok(session, "box");
    CHECK(shape_named(session, "box1") != nullptr);
    CHECK(shape_named(session, "box2") != nullptr);
    ok(session, "delete box1");
    ok(session, "box");
    CHECK(shape_named(session, "box1") != nullptr);
    CHECK(session.document().shape_count() == 2);
}

TEST(session_honours_configured_prefixes) {
    cmd::NamePrefixes prefixes;
    prefixes.box = "B";
    prefixes.coordinate_system = "frame";
    prefixes.parameter = "p";
    Session session = make_session(prefixes);
    ok(session, "box");
    ok(session, "cs");
    ok(session, "param = 1");
    CHECK(shape_named(session, "B1") != nullptr);
    CHECK(system_named(session, "frame1") != nullptr);
    CHECK(parameter_named(session, "p1") != nullptr);
}

// ---- boxes ----

TEST(session_box_defaults) {
    Session session = make_session();
    ok(session, "box");
    const core::Shape* box = shape_named(session, "box1");
    CHECK(box != nullptr);
    if (box != nullptr) {
        CHECK(box->type() == core::PrimitiveType::Box);
        CHECK((box->dimensions() == std::vector<std::string>{"1", "1", "1"}));
        CHECK((box->position() == std::vector<std::string>{"0", "0", "0"}));
        CHECK(session.document().entity(box->coordinate_system())->name() == "origin");
    }
}

TEST(session_box_with_expressions_and_appearance) {
    Session session = make_session();
    ok(session, "param w = 2");
    ok(session, "box top size=(w, 1, w / 2) position=(0, 0, w) color=#FF8800 opacity=0.5");
    const core::Shape* box = shape_named(session, "top");
    CHECK(box != nullptr);
    if (box != nullptr) {
        CHECK(shown(session, box->dimensions()[0]) == "w");
        CHECK(shown(session, box->dimensions()[2]) == "w / 2");
        CHECK(shown(session, box->position()[2]) == "w");
        CHECK(box->color() == "#ff8800");
        CHECK_NEAR(box->opacity(), 0.5, 1e-12);
    }
}

TEST(session_box_in_a_named_coordinate_system) {
    Session session = make_session();
    ok(session, "cs up shift=(0, 0, 1)");
    ok(session, "box b in=up");
    const core::Shape* box = shape_named(session, "b");
    const auto up = session.document().resolve("up");
    CHECK(box != nullptr);
    CHECK(up.has_value());
    if (box != nullptr && up.has_value()) {
        CHECK(box->coordinate_system() == *up);
    }
    bad(session, "box c in=nowhere");
    bad(session, "box c in=b");
}

// ---- coordinate systems ----

TEST(session_cs_shift_rotate_and_identity) {
    Session session = make_session();
    ok(session, "param h = 3");
    ok(session, "cs tilted shift=(0, 0, h) rotate=(0, 30, 0)");
    ok(session, "cs flat identity");
    const core::CoordinateSystem* tilted = system_named(session, "tilted");
    const core::CoordinateSystem* flat = system_named(session, "flat");
    CHECK(tilted != nullptr);
    CHECK(flat != nullptr);
    if (tilted != nullptr) {
        CHECK(shown(session, tilted->shift()[2]) == "h");
        CHECK(tilted->rotate()[1] == "30");
    }
    if (flat != nullptr) {
        CHECK((flat->shift() == std::vector<std::string>{"0", "0", "0"}));
        CHECK((flat->rotate() == std::vector<std::string>{"0", "0", "0"}));
    }
}

TEST(session_use_sets_where_new_things_go) {
    Session session = make_session();
    ok(session, "cs up shift=(0, 0, 1)");
    ok(session, "use up");
    ok(session, "box b");
    ok(session, "cs inner");
    const auto up = session.document().resolve("up");
    CHECK(up.has_value());
    const core::Shape* box = shape_named(session, "b");
    const core::CoordinateSystem* inner = system_named(session, "inner");
    if (up.has_value() && box != nullptr && inner != nullptr) {
        CHECK(box->coordinate_system() == *up);
        CHECK(inner->parent() == std::optional<core::Uuid>(*up));
    }
    bad(session, "use b");
    bad(session, "use nowhere");
}

// ---- set, rename, move ----

TEST(session_set_parameter_and_fields) {
    Session session = make_session();
    ok(session, "param w = 1");
    ok(session, "box b");
    ok(session, "set w = 2");
    ok(session, "set b.width = w * 3");
    ok(session, "set b.size = (4, 5, 6)");
    ok(session, "set b.position = (1, 2, 3)");
    ok(session, "set b.color = #00FF00");
    ok(session, "set b.opacity = 0.25");
    CHECK(parameter_named(session, "w")->source() == "2");
    const core::Shape* box = shape_named(session, "b");
    CHECK(box != nullptr);
    if (box != nullptr) {
        CHECK((box->dimensions() == std::vector<std::string>{"4", "5", "6"}));
        CHECK((box->position() == std::vector<std::string>{"1", "2", "3"}));
        CHECK(box->color() == "#00ff00");
        CHECK_NEAR(box->opacity(), 0.25, 1e-12);
    }
    ok(session, "set b.depth = w");
    if (box != nullptr) {
        CHECK(shown(session, box->dimensions()[2]) == "w");
    }
}

TEST(session_set_rejects_bad_targets_and_values) {
    Session session = make_session();
    ok(session, "param w = 1");
    ok(session, "box b");
    bad(session, "set b = 1");
    bad(session, "set b.nothing = 1");
    bad(session, "set w.x = 1");
    bad(session, "set b.width = (1, 2, 3)");
    bad(session, "set b.size = 5");
    bad(session, "set b.color = red");
    bad(session, "set b.opacity = 2");
    bad(session, "set w = (1, 2, 3)");
    bad(session, "set missing = 1");
    bad(session, "set b.width = unknown_name");
}

TEST(session_set_a_coordinate_system) {
    Session session = make_session();
    ok(session, "cs c");
    ok(session, "set c.shift = (1, 2, 3)");
    ok(session, "set c.rotate = (0, 0, 90)");
    const core::CoordinateSystem* system = system_named(session, "c");
    CHECK(system != nullptr);
    if (system != nullptr) {
        CHECK((system->shift() == std::vector<std::string>{"1", "2", "3"}));
        CHECK((system->rotate() == std::vector<std::string>{"0", "0", "90"}));
    }
    bad(session, "set c.scale = (1, 1, 1)");
}

TEST(session_rename_keeps_expressions_working) {
    Session session = make_session();
    ok(session, "param w = 2");
    ok(session, "box b size=(w, 1, 1)");
    ok(session, "rename w width_param");
    const core::Shape* box = shape_named(session, "b");
    CHECK(box != nullptr);
    if (box != nullptr) {
        CHECK(shown(session, box->dimensions()[0]) == "width_param");
    }
    CHECK(!session.document().resolve("w").has_value());
    bad(session, "rename b width_param");
    bad(session, "rename nothing other");
}

TEST(session_move_changes_only_the_coordinate_system) {
    Session session = make_session();
    ok(session, "param w = 2");
    ok(session, "cs up shift=(0, 0, 1)");
    ok(session, "box b size=(w, 1, 1)");
    ok(session, "move b to up");
    const core::Shape* box = shape_named(session, "b");
    const auto up = session.document().resolve("up");
    CHECK(box != nullptr);
    CHECK(up.has_value());
    if (box != nullptr && up.has_value()) {
        CHECK(box->coordinate_system() == *up);
        CHECK(shown(session, box->dimensions()[0]) == "w");
    }
    bad(session, "move w to up");
    bad(session, "move b to w");
}

// ---- delete ----

TEST(session_delete_without_dependents) {
    Session session = make_session();
    ok(session, "box b");
    const Outcome outcome = ok(session, "delete b");
    CHECK(!outcome.confirmation_needed);
    CHECK(session.document().shape_count() == 0);
}

TEST(session_delete_with_dependents_needs_force) {
    Session session = make_session();
    ok(session, "param w = 2");
    ok(session, "box b size=(w, 1, 1)");
    const Outcome refused = session.execute_line("delete w");
    CHECK(!refused.ok);
    CHECK(refused.confirmation_needed);
    CHECK(contains(refused.message, "b"));
    CHECK(contains(refused.message, "force"));
    CHECK(session.document().parameter_count() == 1);
    CHECK(session.document().shape_count() == 1);

    ok(session, "delete w force");
    CHECK(session.document().parameter_count() == 0);
    CHECK(session.document().shape_count() == 0);

    ok(session, "undo");
    CHECK(session.document().parameter_count() == 1);
    CHECK(session.document().shape_count() == 1);
    const core::Shape* box = shape_named(session, "b");
    CHECK(box != nullptr);
    if (box != nullptr) {
        CHECK(shown(session, box->dimensions()[0]) == "w");
    }
}

TEST(session_delete_follows_chains_of_dependents) {
    Session session = make_session();
    ok(session, "param a = 1");
    ok(session, "param b = a + 1");
    ok(session, "box c size=(b, 1, 1)");
    ok(session, "param unrelated = 5");
    const Outcome refused = session.execute_line("delete a");
    CHECK(refused.confirmation_needed);
    ok(session, "delete a force");
    CHECK(session.document().parameter_count() == 1);
    CHECK(parameter_named(session, "unrelated") != nullptr);
    CHECK(session.document().shape_count() == 0);
}

TEST(session_deleting_a_coordinate_system_removes_what_is_in_it) {
    Session session = make_session();
    ok(session, "cs up shift=(0, 0, 1)");
    ok(session, "cs inner parent=up");
    ok(session, "box b in=inner");
    ok(session, "box keep");
    const Outcome refused = session.execute_line("delete up");
    CHECK(refused.confirmation_needed);
    ok(session, "delete up force");
    CHECK(system_named(session, "up") == nullptr);
    CHECK(system_named(session, "inner") == nullptr);
    CHECK(shape_named(session, "b") == nullptr);
    CHECK(shape_named(session, "keep") != nullptr);
}

TEST(session_the_root_coordinate_system_cannot_be_deleted) {
    Session session = make_session();
    bad(session, "delete origin");
    bad(session, "delete origin force");
    CHECK(system_named(session, "origin") != nullptr);
}

TEST(session_deleting_the_current_coordinate_system_falls_back_to_the_root) {
    Session session = make_session();
    ok(session, "cs up shift=(0, 0, 1)");
    ok(session, "use up");
    ok(session, "delete up");
    ok(session, "box b");
    const core::Shape* box = shape_named(session, "b");
    CHECK(box != nullptr);
    if (box != nullptr) {
        CHECK(session.document().entity(box->coordinate_system())->name() == "origin");
    }
}

// ---- undo, redo, rollback ----

TEST(session_undo_and_redo) {
    Session session = make_session();
    bad(session, "undo");
    bad(session, "redo");
    ok(session, "param w = 1");
    ok(session, "param v = 2");
    CHECK(session.can_undo());
    ok(session, "undo");
    CHECK(session.document().parameter_count() == 1);
    CHECK(session.can_redo());
    ok(session, "redo");
    CHECK(session.document().parameter_count() == 2);
    CHECK(parameter_named(session, "v") != nullptr);
    ok(session, "undo");
    ok(session, "undo");
    CHECK(session.document().parameter_count() == 0);
    bad(session, "undo");
}

TEST(session_a_new_edit_clears_redo) {
    Session session = make_session();
    ok(session, "param w = 1");
    ok(session, "undo");
    CHECK(session.can_redo());
    ok(session, "param v = 2");
    CHECK(!session.can_redo());
    bad(session, "redo");
}

TEST(session_a_failed_command_changes_nothing) {
    Session session = make_session();
    ok(session, "param a = 1");
    ok(session, "param b = a + 1");
    bad(session, "set a = b");
    CHECK(parameter_named(session, "a")->source() == "1");
    ok(session, "undo");
    CHECK(session.document().parameter_count() == 1);
    CHECK(parameter_named(session, "a") != nullptr);
    CHECK(parameter_named(session, "b") == nullptr);
}

TEST(session_undo_does_not_undo_use) {
    Session session = make_session();
    ok(session, "cs up shift=(0, 0, 1)");
    ok(session, "use up");
    ok(session, "param w = 1");
    ok(session, "undo");
    ok(session, "box b");
    const core::Shape* box = shape_named(session, "b");
    const auto up = session.document().resolve("up");
    CHECK(box != nullptr);
    CHECK(up.has_value());
    if (box != nullptr && up.has_value()) {
        CHECK(box->coordinate_system() == *up);
    }
}

// ---- dirty state, other commands ----

TEST(session_tracks_unsaved_changes) {
    Session session = make_session();
    CHECK(!session.dirty());
    ok(session, "param w = 1");
    CHECK(session.dirty());
    ok(session, "undo");
    CHECK(!session.dirty());
    ok(session, "redo");
    CHECK(session.dirty());
}

TEST(session_blank_lines_comments_errors_quit_and_help) {
    Session session = make_session();
    CHECK(session.execute_line("").ok);
    CHECK(session.execute_line("// note").ok);
    CHECK(session.execute_line("").message.empty());
    const Outcome error = bad(session, "frobnicate");
    CHECK(contains(error.message, "unknown command"));
    CHECK(!session.execute_line("help").message.empty());
    const Outcome quit = session.execute_line("quit");
    CHECK(quit.ok);
    CHECK(quit.quit);
    CHECK(!session.execute_line("list").quit);
}

TEST(session_list_shows_everything) {
    Session session = make_session();
    ok(session, "param w = 2");
    ok(session, "cs up shift=(0, 0, w)");
    ok(session, "box b size=(w, 1, 1) in=up");
    const Outcome outcome = ok(session, "list");
    CHECK(contains(outcome.message, "origin"));
    CHECK(contains(outcome.message, "up"));
    CHECK(contains(outcome.message, "w = 2"));
    CHECK(contains(outcome.message, "b (box)"));
}

// ---- files ----

TEST(session_save_and_open_round_trip) {
    const std::filesystem::path path =
        std::filesystem::temp_directory_path() / "ultrasimple_session_test.usm";
    std::filesystem::remove(path);
    {
        Session session(core::Document(), path);
        ok(session, "param w = 2");
        ok(session, "cs up shift=(0, 0, w)");
        ok(session, "box b size=(w, 1, 1) in=up color=#123456 opacity=0.5");
        CHECK(session.dirty());
        ok(session, "save");
        CHECK(!session.dirty());
    }
    Session loaded = Session::open(path);
    CHECK(!loaded.dirty());
    CHECK(loaded.document().parameter_count() == 1);
    CHECK(loaded.document().shape_count() == 1);
    const core::Shape* box = shape_named(loaded, "b");
    CHECK(box != nullptr);
    if (box != nullptr) {
        CHECK(shown(loaded, box->dimensions()[0]) == "w");
        CHECK(box->color() == "#123456");
    }
    ok(loaded, "param extra = 1");
    CHECK(loaded.dirty());
    std::filesystem::remove(path);
}

TEST(session_open_refuses_a_missing_file) {
    const std::filesystem::path missing =
        std::filesystem::temp_directory_path() / "ultrasimple_no_such_model.usm";
    std::filesystem::remove(missing);
    bool threw = false;
    try {
        (void)Session::open(missing);
    } catch (const cmd::SessionError&) {
        threw = true;
    }
    CHECK(threw);
}

TEST(session_save_without_a_file_fails) {
    Session session = make_session();
    bad(session, "save");
}
