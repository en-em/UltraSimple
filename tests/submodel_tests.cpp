#include <filesystem>
#include <fstream>
#include <string>
#include <utility>

#include "cmd/command_parser.hpp"
#include "cmd/session.hpp"
#include "cmd/submodel_path.hpp"
#include "io/json_format.hpp"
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

// A folder that is emptied on creation and removed again at the end.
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

// A saved model that holds one parameter.
void make_model(const std::filesystem::path& file) {
    std::filesystem::create_directories(file.parent_path());
    Session session(core::Document(), file);
    ok(session, "param h = 1");
    ok(session, "save");
}

// An empty model saved as main.usm in `dir`.
Session make_container(const std::filesystem::path& dir) {
    Session session(core::Document(), dir / "main.usm");
    ok(session, "save");
    return session;
}

const char* const kRootId = "00000000000000000000000000000001";

std::string model_json(const std::string& extra = {}) {
    return std::string(
               R"({"format_version": 1, "coordinate_systems": [{"id": "00000000000000000000000000000001", "name": "origin", "parent": null}])") +
           extra + "}";
}

std::string submodel_member(const std::string& path, const std::string& system_id) {
    return R"(, "submodels": [{"id": "00000000000000000000000000000009", "name": "back", "path": ")" +
           path + R"(", "coordinate_system": ")" + system_id + R"("}])";
}

const cmd::SubCommand* as_sub(const cmd::ParseOutcome& outcome) {
    if (!outcome.command.has_value()) {
        return nullptr;
    }
    return std::get_if<cmd::SubCommand>(&*outcome.command);
}

bool path_rejected(const std::string& text) {
    try {
        (void)cmd::normalize_submodel_path(text);
    } catch (const cmd::SubmodelPathError&) {
        return true;
    }
    return false;
}

}  // namespace

// ---- parsing ----

TEST(sub_parser_reads_name_path_and_coordinate_system) {
    const cmd::ParseOutcome plain = cmd::parse_line("sub leg");
    const cmd::SubCommand* first = as_sub(plain);
    CHECK(first != nullptr);
    if (first != nullptr) {
        CHECK(first->name == "leg");
        CHECK(!first->path.has_value());
        CHECK(!first->in.has_value());
    }

    const cmd::ParseOutcome full = cmd::parse_line("sub leg parts/leg.usm in=up");
    const cmd::SubCommand* second = as_sub(full);
    CHECK(second != nullptr);
    if (second != nullptr) {
        CHECK(second->name == "leg");
        CHECK(second->path == std::optional<std::string>("parts/leg.usm"));
        CHECK(second->in == std::optional<std::string>("up"));
    }

    const cmd::ParseOutcome reordered = cmd::parse_line("sub leg in=up other.usm");
    const cmd::SubCommand* third = as_sub(reordered);
    CHECK(third != nullptr);
    if (third != nullptr) {
        CHECK(third->path == std::optional<std::string>("other.usm"));
        CHECK(third->in == std::optional<std::string>("up"));
    }
}

TEST(sub_parser_reads_quoted_paths) {
    const cmd::ParseOutcome spaced = cmd::parse_line(R"(sub leg "parts/oak leg.usm")");
    const cmd::SubCommand* first = as_sub(spaced);
    CHECK(first != nullptr);
    if (first != nullptr) {
        CHECK(first->path == std::optional<std::string>("parts/oak leg.usm"));
    }

    const cmd::ParseOutcome escaped = cmd::parse_line(R"(sub leg "a\"b\\c.usm")");
    const cmd::SubCommand* second = as_sub(escaped);
    CHECK(second != nullptr);
    if (second != nullptr) {
        CHECK(second->path == std::optional<std::string>(std::string("a\"b\\c.usm")));
    }

    const cmd::ParseOutcome named_in = cmd::parse_line(R"(sub leg "in=x.usm")");
    const cmd::SubCommand* third = as_sub(named_in);
    CHECK(third != nullptr);
    if (third != nullptr) {
        CHECK(third->path == std::optional<std::string>("in=x.usm"));
        CHECK(!third->in.has_value());
    }
}

TEST(sub_parser_rejects_bad_input) {
    CHECK(!cmd::parse_line("sub").ok());
    CHECK(!cmd::parse_line("sub 1leg").ok());
    CHECK(!cmd::parse_line(R"(sub "leg")").ok());
    CHECK(!cmd::parse_line("sub leg a.usm b.usm").ok());
    CHECK(!cmd::parse_line(R"(sub leg "unclosed)").ok());
    CHECK(!cmd::parse_line(R"(sub leg "x"y)").ok());
    CHECK(!cmd::parse_line("sub leg in=").ok());
    CHECK(!cmd::parse_line("sub leg in=up in=down").ok());
    CHECK(cmd::parse_line("sub leg").ok());
}

// ---- paths ----

TEST(sub_path_is_stored_with_forward_slashes) {
    CHECK(cmd::normalize_submodel_path("leg.usm") == "leg.usm");
    CHECK(cmd::normalize_submodel_path("parts\\oak.usm") == "parts/oak.usm");
    CHECK(cmd::normalize_submodel_path("../x/leg.usm") == "../x/leg.usm");
    CHECK(cmd::normalize_submodel_path("my model.usm") == "my model.usm");
}

TEST(sub_path_rejects_empty_and_absolute_paths) {
    CHECK(path_rejected(""));
    CHECK(path_rejected("   "));
    CHECK(path_rejected("/abs/x.usm"));
    CHECK(path_rejected("\\\\server\\share\\x.usm"));
    CHECK(path_rejected("C:/x.usm"));
    CHECK(path_rejected("c:x.usm"));
    CHECK(!path_rejected("cx.usm"));
}

TEST(sub_path_starts_from_the_given_folder) {
    const std::filesystem::path resolved =
        cmd::resolve_submodel_path(std::filesystem::path("/models/table"), "../parts/leg.usm");
    CHECK(resolved.generic_string() == "/models/parts/leg.usm");
}

// ---- the command ----

TEST(sub_adds_a_submodel_and_undo_redo_work) {
    TempDir dir("ultrasimple_sub_basic");
    make_model(dir.path / "leg.usm");
    Session session = make_container(dir.path);

    const Outcome outcome = ok(session, "sub leg");
    CHECK(contains(outcome.message, "leg"));
    CHECK(session.document().submodel_count() == 1);
    CHECK(session.dirty());

    const auto id = session.document().resolve("leg");
    CHECK(id.has_value());
    if (id.has_value()) {
        const core::Submodel* instance = session.document().submodel(*id);
        CHECK(instance != nullptr);
        if (instance != nullptr) {
            CHECK(instance->path() == "leg.usm");
            CHECK(session.document().entity(instance->coordinate_system())->name() == "origin");
        }
    }

    ok(session, "undo");
    CHECK(session.document().submodel_count() == 0);
    ok(session, "redo");
    CHECK(session.document().submodel_count() == 1);
}

TEST(sub_takes_a_path_in_a_subfolder_and_a_coordinate_system) {
    TempDir dir("ultrasimple_sub_folder");
    make_model(dir.path / "parts" / "oak.usm");
    Session session = make_container(dir.path);

    ok(session, "cs up shift=(0, 0, 1)");
    ok(session, "sub top parts/oak.usm in=up");
    ok(session, "sub top2 \"parts\\\\oak.usm\"");
    CHECK(session.document().submodel_count() == 2);

    const auto top = session.document().resolve("top");
    const auto top2 = session.document().resolve("top2");
    const auto up = session.document().resolve("up");
    CHECK(top.has_value());
    CHECK(top2.has_value());
    CHECK(up.has_value());
    if (top.has_value() && top2.has_value() && up.has_value()) {
        CHECK(session.document().submodel(*top)->path() == "parts/oak.usm");
        CHECK(session.document().submodel(*top)->coordinate_system() == *up);
        CHECK(session.document().submodel(*top2)->path() == "parts/oak.usm");
    }
}

TEST(sub_uses_the_working_coordinate_system) {
    TempDir dir("ultrasimple_sub_use");
    make_model(dir.path / "leg.usm");
    Session session = make_container(dir.path);
    ok(session, "cs up shift=(0, 0, 1)");
    ok(session, "use up");
    ok(session, "sub leg");
    const auto id = session.document().resolve("leg");
    const auto up = session.document().resolve("up");
    CHECK(id.has_value());
    CHECK(up.has_value());
    if (id.has_value() && up.has_value()) {
        CHECK(session.document().submodel(*id)->coordinate_system() == *up);
    }
}

TEST(sub_path_does_not_depend_on_the_working_directory) {
    TempDir dir("ultrasimple_sub_cwd_model");
    TempDir elsewhere("ultrasimple_sub_cwd_other");
    make_model(dir.path / "leg.usm");

    const std::filesystem::path original = std::filesystem::current_path();
    std::filesystem::current_path(dir.path);
    Session session(core::Document(), std::filesystem::path("main.usm"));
    std::filesystem::current_path(elsewhere.path);

    const Outcome outcome = session.execute_line("sub leg");
    std::filesystem::current_path(original);

    CHECK(outcome.ok);
    CHECK(session.document().submodel_count() == 1);
    CHECK(session.base_directory() == std::filesystem::weakly_canonical(dir.path));
}

TEST(sub_refuses_files_that_cannot_be_used) {
    TempDir dir("ultrasimple_sub_unusable");
    make_model(dir.path / "leg.usm");
    write_file(dir.path / "broken.usm", "this is not json");
    write_file(dir.path / "bad.usm",
               model_json(R"(, "parameters": [{"id": "00000000000000000000000000000002", "name": "p", "expr": "nothing + 1"}])"));
    Session session = make_container(dir.path);

    const Outcome missing = bad(session, "sub nothing");
    CHECK(contains(missing.message, "not found"));
    bad(session, "sub broken");
    const Outcome failing = bad(session, "sub bad");
    CHECK(contains(failing.message, "does not evaluate"));
    CHECK(session.document().submodel_count() == 0);
    CHECK(!session.can_undo());
}

TEST(sub_refuses_bad_arguments) {
    TempDir dir("ultrasimple_sub_arguments");
    make_model(dir.path / "leg.usm");
    Session session = make_container(dir.path);

    bad(session, "sub abs /tmp/x.usm");
    bad(session, "sub drive C:/x.usm");
    bad(session, "sub empty \"\"");
    bad(session, "sub leg3 leg.usm in=nowhere");
    ok(session, "sub leg");
    bad(session, "sub leg");
    bad(session, "sub origin leg.usm");
    CHECK(session.document().submodel_count() == 1);
}

TEST(sub_needs_a_model_file) {
    const std::filesystem::path no_file;
    Session session(core::Document(), no_file);
    const Outcome outcome = bad(session, "sub leg");
    CHECK(contains(outcome.message, "no file"));
}

TEST(sub_refuses_a_model_that_would_include_itself) {
    TempDir dir("ultrasimple_sub_loop");
    Session own = make_container(dir.path);
    const Outcome self = bad(own, "sub main");
    CHECK(contains(self.message, "itself"));

    Session first(core::Document(), dir.path / "a.usm");
    ok(first, "save");
    write_file(dir.path / "b.usm", model_json(submodel_member("a.usm", kRootId)));
    const Outcome loop = bad(first, "sub b");
    CHECK(contains(loop.message, "itself"));
    CHECK(first.document().submodel_count() == 0);
}

TEST(sub_allows_a_child_that_includes_a_missing_file) {
    TempDir dir("ultrasimple_sub_missing_grandchild");
    write_file(dir.path / "b.usm", model_json(submodel_member("gone.usm", kRootId)));
    Session session = make_container(dir.path);
    ok(session, "sub b");
    CHECK(session.document().submodel_count() == 1);
}

// ---- listing, deleting, saving ----

TEST(sub_is_listed) {
    TempDir dir("ultrasimple_sub_list");
    make_model(dir.path / "leg.usm");
    Session session = make_container(dir.path);
    CHECK(!contains(ok(session, "list").message, "Submodels"));
    ok(session, "cs up shift=(0, 0, 1)");
    ok(session, "sub leg in=up");
    const Outcome listing = ok(session, "list");
    CHECK(contains(listing.message, "Submodels:"));
    CHECK(contains(listing.message, "leg (submodel) -> leg.usm in up"));
    CHECK(contains(ok(session, "help").message, "sub name"));
}

TEST(sub_follows_its_coordinate_system_when_deleted) {
    TempDir dir("ultrasimple_sub_delete");
    make_model(dir.path / "leg.usm");
    Session session = make_container(dir.path);
    ok(session, "cs up shift=(0, 0, 1)");
    ok(session, "sub leg in=up");
    const auto id = session.document().resolve("leg");
    CHECK(id.has_value());

    const Outcome refused = session.execute_line("delete up");
    CHECK(refused.confirmation_needed);
    CHECK(contains(refused.message, "leg"));
    CHECK(session.document().submodel_count() == 1);

    ok(session, "delete up force");
    CHECK(session.document().submodel_count() == 0);
    if (id.has_value()) {
        CHECK(session.document().is_tombstoned(*id));
    }

    ok(session, "undo");
    CHECK(session.document().submodel_count() == 1);
    ok(session, "delete leg");
    CHECK(session.document().submodel_count() == 0);
}

TEST(sub_can_be_renamed) {
    TempDir dir("ultrasimple_sub_rename");
    make_model(dir.path / "leg.usm");
    Session session = make_container(dir.path);
    ok(session, "sub leg");
    ok(session, "rename leg foot");
    CHECK(session.document().resolve("foot").has_value());
    CHECK(!session.document().resolve("leg").has_value());
    bad(session, "move foot to origin");
}

TEST(sub_is_saved_and_loaded) {
    TempDir dir("ultrasimple_sub_save");
    make_model(dir.path / "leg.usm");
    {
        Session session = make_container(dir.path);
        ok(session, "cs up shift=(0, 0, 1)");
        ok(session, "sub leg in=up");
        ok(session, "save");
        CHECK(!session.dirty());
    }

    Session loaded = Session::open(dir.path / "main.usm");
    CHECK(loaded.load_warnings().empty());
    CHECK(!loaded.dirty());
    CHECK(loaded.document().submodel_count() == 1);
    CHECK(contains(ok(loaded, "list").message, "leg (submodel) -> leg.usm in up"));
}

// ---- file data ----

TEST(sub_file_data_round_trips_through_json) {
    TempDir dir("ultrasimple_sub_json");
    make_model(dir.path / "leg.usm");
    Session session = make_container(dir.path);
    ok(session, "sub leg");

    const io::FileData data = io::snapshot(session.document());
    CHECK(data.submodels.size() == 1);
    const io::FileData again = io::parse_json_text(io::to_json_text(data));
    CHECK(again == data);
    CHECK(contains(io::to_json_text(data), "\"submodels\""));

    const io::LoadResult rebuilt = io::build_document(again);
    CHECK(rebuilt.warnings.empty());
    CHECK(rebuilt.document.submodel_count() == 1);
}

TEST(sub_array_may_be_absent_in_a_file) {
    const io::FileData data = io::parse_json_text(model_json());
    CHECK(data.submodels.empty());
}

TEST(sub_entry_without_a_path_is_a_load_error) {
    const std::string text = model_json(
        R"(, "submodels": [{"id": "00000000000000000000000000000009", "name": "back", "coordinate_system": "00000000000000000000000000000001"}])");
    bool threw = false;
    try {
        (void)io::parse_json_text(text);
    } catch (const io::FormatError& error) {
        threw = true;
        CHECK(error.path() == "submodels[0].path");
    }
    CHECK(threw);
}

TEST(sub_entry_in_a_missing_coordinate_system_is_skipped_with_a_warning) {
    const io::FileData data =
        io::parse_json_text(model_json(submodel_member("a.usm", "0000000000000000000000000000000f")));
    const io::LoadResult loaded = io::build_document(data);
    CHECK(loaded.document.submodel_count() == 0);
    CHECK(loaded.warnings.size() == 1);
    if (!loaded.warnings.empty()) {
        CHECK(contains(loaded.warnings.front(), "skipped"));
    }
}
