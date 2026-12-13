#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <string>
#include <system_error>
#include <utility>

#include "cmd/session.hpp"
#include "cmd/submodel_check.hpp"
#include "io/snapshot.hpp"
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

Outcome bad(Session& session, const std::string& line) {
    Outcome outcome = session.execute_line(line);
    if (outcome.ok) {
        test::report_failure(__FILE__, __LINE__, "'" + line + "' should have failed");
    }
    return outcome;
}

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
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

void write_file(const std::filesystem::path& file, const std::string& text) {
    std::filesystem::create_directories(file.parent_path());
    std::ofstream out(file, std::ios::binary);
    out << text;
}

void make_model(const std::filesystem::path& file) {
    std::filesystem::create_directories(file.parent_path());
    Session session(core::Document(), file);
    ok(session, "param h = 1");
    ok(session, "save");
}

Session make_container(const std::filesystem::path& dir, const std::string& file = "main.usm") {
    Session session(core::Document(), dir / file);
    ok(session, "save");
    return session;
}

const char* const kRootId = "00000000000000000000000000000001";

// A model with one coordinate system and, after `extra`, any more members.
std::string model_json(const std::string& extra = {}) {
    return std::string(
               R"({"format_version": 1, "coordinate_systems": [{"id": "00000000000000000000000000000001", "name": "origin", "parent": null}])") +
           extra + "}";
}

// The `submodels` member with one instance in the root coordinate system.
std::string one_submodel(const std::string& name, const std::string& path) {
    return R"(, "submodels": [{"id": "00000000000000000000000000000009", "name": ")" + name +
           R"(", "path": ")" + path + R"(", "coordinate_system": ")" + kRootId + R"("}])";
}

std::string failing_model() {
    return model_json(
        R"(, "parameters": [{"id": "00000000000000000000000000000002", "name": "p", "expr": "nothing + 1"}])");
}

std::string first_warning(const Session& session) {
    return session.load_warnings().empty() ? std::string() : session.load_warnings().front();
}

}  // namespace

// ---- unresolved submodels (loading) ----

TEST(unresolved_missing_file_is_kept_and_reported) {
    TempDir dir("ultrasimple_unres_missing");
    write_file(dir.path / "main.usm", model_json(one_submodel("leg", "gone.usm")));

    Session session = Session::open(dir.path / "main.usm");
    CHECK(session.document().submodel_count() == 1);
    CHECK(session.load_warnings().size() == 1);
    CHECK(first_warning(session) == "submodel 'leg': gone.usm: file not found");
    CHECK(!session.dirty());

    const std::vector<cmd::UnresolvedSubmodel> unresolved = session.unresolved_submodels();
    CHECK(unresolved.size() == 1);
    CHECK(contains(ok(session, "list").message, "leg (submodel, unresolved: file not found)"));
}

TEST(unresolved_invalid_file_is_kept_and_reported) {
    TempDir dir("ultrasimple_unres_invalid");
    write_file(dir.path / "leg.usm", "this is not json");
    write_file(dir.path / "main.usm", model_json(one_submodel("leg", "leg.usm")));

    Session session = Session::open(dir.path / "main.usm");
    CHECK(session.document().submodel_count() == 1);
    CHECK(contains(first_warning(session), "submodel 'leg': leg.usm: not a valid model file"));
    CHECK(contains(ok(session, "list").message, "leg (submodel, unresolved: not a valid model file"));
}

TEST(unresolved_child_that_does_not_evaluate_is_kept_and_reported) {
    TempDir dir("ultrasimple_unres_evaluate");
    write_file(dir.path / "leg.usm", failing_model());
    write_file(dir.path / "main.usm", model_json(one_submodel("leg", "leg.usm")));

    Session session = Session::open(dir.path / "main.usm");
    CHECK(session.document().submodel_count() == 1);
    CHECK(contains(first_warning(session), "leg.usm: does not evaluate"));
    CHECK(contains(ok(session, "list").message, "unresolved: does not evaluate"));
}

TEST(unresolved_cyclic_child_is_kept_and_reported_without_hanging) {
    TempDir dir("ultrasimple_unres_cycle");
    write_file(dir.path / "main.usm", model_json(one_submodel("leg", "leg.usm")));
    write_file(dir.path / "leg.usm", model_json(one_submodel("back", "main.usm")));

    Session session = Session::open(dir.path / "main.usm");
    CHECK(session.document().submodel_count() == 1);
    CHECK(contains(first_warning(session), "submodel 'leg': leg.usm: it would include itself"));
    CHECK(contains(first_warning(session), "main.usm -> leg.usm -> main.usm"));
}

TEST(unresolved_child_that_loops_among_its_own_children_is_reported) {
    TempDir dir("ultrasimple_unres_inner_loop");
    write_file(dir.path / "main.usm", model_json(one_submodel("leg", "leg.usm")));
    write_file(dir.path / "leg.usm", model_json(one_submodel("other", "other.usm")));
    write_file(dir.path / "other.usm", model_json(one_submodel("again", "leg.usm")));

    Session session = Session::open(dir.path / "main.usm");
    CHECK(contains(first_warning(session), "it would include itself"));
}

TEST(unresolved_usable_child_gives_no_warning_and_a_plain_list_line) {
    TempDir dir("ultrasimple_unres_usable");
    make_model(dir.path / "leg.usm");
    write_file(dir.path / "main.usm", model_json(one_submodel("leg", "leg.usm")));

    Session session = Session::open(dir.path / "main.usm");
    CHECK(session.load_warnings().empty());
    CHECK(session.unresolved_submodels().empty());
    const Outcome listing = ok(session, "list");
    CHECK(contains(listing.message, "leg (submodel) -> leg.usm in origin"));
    CHECK(!contains(listing.message, "unresolved"));
}

TEST(unresolved_instance_survives_save_and_load_unchanged) {
    TempDir dir("ultrasimple_unres_save");
    write_file(dir.path / "main.usm", model_json(one_submodel("leg", "gone.usm")));

    Session first = Session::open(dir.path / "main.usm");
    const io::FileData before = io::snapshot(first.document());
    ok(first, "param extra = 1");
    ok(first, "save");

    Session second = Session::open(dir.path / "main.usm");
    const io::FileData after = io::snapshot(second.document());
    CHECK(after.submodels.size() == 1);
    CHECK(before.submodels == after.submodels);
    CHECK(first_warning(second) == "submodel 'leg': gone.usm: file not found");
}

TEST(unresolved_status_follows_the_file_on_disk) {
    TempDir dir("ultrasimple_unres_follows_disk");
    write_file(dir.path / "main.usm", model_json(one_submodel("leg", "leg.usm")));

    Session session = Session::open(dir.path / "main.usm");
    CHECK(session.unresolved_submodels().size() == 1);
    make_model(dir.path / "leg.usm");
    CHECK(session.unresolved_submodels().empty());
    std::filesystem::remove(dir.path / "leg.usm");
    CHECK(session.unresolved_submodels().size() == 1);
}

TEST(unresolved_instance_cannot_be_used_in_an_expression) {
    TempDir dir("ultrasimple_unres_expression");
    write_file(dir.path / "main.usm", model_json(one_submodel("leg", "gone.usm")));

    Session session = Session::open(dir.path / "main.usm");
    const Outcome outcome = bad(session, "param p = leg + 1");
    CHECK(contains(outcome.message, "submodel 'leg' is unresolved"));
    CHECK(contains(outcome.message, "file not found"));
    CHECK(session.document().parameter_count() == 0);
    CHECK(!session.can_undo());

    ok(session, "param q = 2");
    ok(session, "rename leg foot");
    CHECK(session.document().submodel_count() == 1);
}

TEST(usable_instance_is_still_not_a_scalar) {
    TempDir dir("ultrasimple_unres_scalar");
    make_model(dir.path / "leg.usm");
    Session session = make_container(dir.path);
    ok(session, "sub leg");
    bad(session, "param p = leg + 1");
    CHECK(session.document().parameter_count() == 0);
}

TEST(unresolved_sub_command_still_fails_and_changes_nothing) {
    TempDir dir("ultrasimple_unres_sub_fails");
    write_file(dir.path / "bad.usm", failing_model());
    write_file(dir.path / "broken.usm", "{");
    Session session = make_container(dir.path);

    const Outcome missing = bad(session, "sub nothing");
    CHECK(contains(missing.message, "nothing.usm: file not found"));
    CHECK(contains(bad(session, "sub broken").message, "not a valid model file"));
    CHECK(contains(bad(session, "sub bad").message, "does not evaluate"));
    CHECK(session.document().submodel_count() == 0);
    CHECK(!session.can_undo());
}

// ---- include cycles ----

TEST(cycle_direct_self_inclusion_is_refused) {
    TempDir dir("ultrasimple_cycle_self");
    Session session = make_container(dir.path);
    const Outcome outcome = bad(session, "sub main");
    CHECK(contains(outcome.message, "itself"));
    CHECK(session.document().submodel_count() == 0);
}

TEST(cycle_in_two_steps_shows_the_chain) {
    TempDir dir("ultrasimple_cycle_two");
    Session session = make_container(dir.path, "a.usm");
    write_file(dir.path / "b.usm", model_json(one_submodel("back", "a.usm")));
    const Outcome outcome = bad(session, "sub b");
    CHECK(contains(outcome.message, "a.usm -> b.usm -> a.usm"));
    CHECK(session.document().submodel_count() == 0);
    CHECK(!session.can_undo());
}

TEST(cycle_in_three_steps_shows_the_chain) {
    TempDir dir("ultrasimple_cycle_three");
    Session session = make_container(dir.path, "a.usm");
    write_file(dir.path / "b.usm", model_json(one_submodel("next", "c.usm")));
    write_file(dir.path / "c.usm", model_json(one_submodel("back", "a.usm")));
    const Outcome outcome = bad(session, "sub b");
    CHECK(contains(outcome.message, "a.usm -> b.usm -> c.usm -> a.usm"));
}

TEST(cycle_through_a_parent_folder_is_found) {
    TempDir dir("ultrasimple_cycle_dotdot");
    Session session = make_container(dir.path, "a.usm");
    write_file(dir.path / "x" / "b.usm", model_json(one_submodel("back", "../a.usm")));
    const Outcome outcome = bad(session, "sub b x/b.usm");
    CHECK(contains(outcome.message, "itself"));

    write_file(dir.path / "y" / "c.usm", model_json(one_submodel("back", "../x/../a.usm")));
    CHECK(contains(bad(session, "sub c y/c.usm").message, "itself"));
}

TEST(cycle_through_a_symbolic_link_is_found_where_links_can_be_made) {
    TempDir dir("ultrasimple_cycle_symlink");
    Session session = make_container(dir.path, "a.usm");
    std::error_code error;
    std::filesystem::create_symlink(dir.path / "a.usm", dir.path / "link.usm", error);
    if (error) {
        return;
    }
    write_file(dir.path / "b.usm", model_json(one_submodel("back", "link.usm")));
    CHECK(contains(bad(session, "sub b").message, "itself"));
}

TEST(cycle_through_differently_cased_paths_is_found_on_case_insensitive_systems) {
    TempDir dir("ultrasimple_cycle_case");
    Session session = make_container(dir.path, "a.usm");
    if (!std::filesystem::exists(dir.path / "A.USM")) {
        return;
    }
    write_file(dir.path / "b.usm", model_json(one_submodel("back", "A.USM")));
    CHECK(contains(bad(session, "sub b").message, "itself"));
    CHECK(cmd::same_file(dir.path / "a.usm", dir.path / "A.USM"));
}

TEST(cycle_same_child_included_twice_is_not_a_cycle) {
    TempDir dir("ultrasimple_cycle_twice");
    make_model(dir.path / "leg.usm");
    Session session = make_container(dir.path);
    ok(session, "sub first leg.usm");
    ok(session, "sub second leg.usm");
    CHECK(session.document().submodel_count() == 2);
    CHECK(session.unresolved_submodels().empty());
}

TEST(cycle_shared_grandchild_is_not_a_cycle) {
    TempDir dir("ultrasimple_cycle_diamond");
    make_model(dir.path / "leg.usm");
    write_file(dir.path / "b.usm", model_json(one_submodel("leg", "leg.usm")));
    write_file(dir.path / "c.usm", model_json(one_submodel("leg", "leg.usm")));
    Session session = make_container(dir.path);
    ok(session, "sub b");
    ok(session, "sub c");
    CHECK(session.document().submodel_count() == 2);
}

TEST(cycle_very_deep_chain_gives_a_clear_error) {
    TempDir dir("ultrasimple_cycle_deep");
    const int length = 40;
    for (int i = 0; i < length; ++i) {
        const std::string name = "f" + std::to_string(i) + ".usm";
        if (i + 1 < length) {
            write_file(dir.path / name,
                       model_json(one_submodel("next", "f" + std::to_string(i + 1) + ".usm")));
        } else {
            write_file(dir.path / name, model_json());
        }
    }
    Session session = make_container(dir.path);
    const Outcome outcome = bad(session, "sub f0");
    CHECK(contains(outcome.message, "nested more than"));
    CHECK(session.document().submodel_count() == 0);
}
