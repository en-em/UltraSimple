#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "app/cli.hpp"
#include "test_framework.hpp"

using namespace ultrasimple::app;

namespace {

struct Result {
    int status;
    std::string out;
    std::string err;
};

Result cli(const std::vector<std::string>& args, const std::string& input = "") {
    std::istringstream in(input);
    std::ostringstream out;
    std::ostringstream err;
    const int status = run_cli(args, in, out, err);
    return {status, out.str(), err.str()};
}

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

std::string temp_path(const std::string& name) {
    return (std::filesystem::temp_directory_path() / ("ultrasimple_shell_" + name)).string();
}

std::string write_file(const std::string& name, const std::string& text) {
    const std::string path = temp_path(name);
    std::ofstream stream(path, std::ios::binary);
    stream << text;
    return path;
}

// A config file with default settings, so a user's own config cannot change results.
std::string quiet_config() { return write_file("config.json", "{}"); }

std::string new_model(const std::string& name) {
    const std::string path = temp_path(name);
    std::filesystem::remove(path);
    const Result created = cli({"new", path});
    CHECK(created.status == kExitOk);
    return path;
}

std::string summary(const std::string& model) {
    const Result checked = cli({"check", model});
    CHECK(checked.status == kExitOk);
    return checked.out;
}

}  // namespace

TEST(shell_help_lists_edit_run_and_config) {
    const Result result = cli({"help"});
    CHECK(contains(result.out, "edit"));
    CHECK(contains(result.out, "run"));
    CHECK(contains(result.out, "--config"));
}

// ---- run ----

TEST(shell_run_applies_a_script_and_saves) {
    const std::string model = new_model("run_saves.usm");
    const std::string script =
        write_file("run_saves.txt", "// a small model\nparam w = 2\n\nbox b size=(w, 1, 1)\nsave\n");
    const Result result = cli({"--config", quiet_config(), "run", model, script});
    CHECK(result.status == kExitOk);
    CHECK(result.err.empty());
    const std::string text = summary(model);
    CHECK(contains(text, "w = 2"));
    CHECK(contains(text, "b (box)"));
}

TEST(shell_run_does_not_save_by_itself) {
    const std::string model = new_model("run_nosave.usm");
    const std::string script = write_file("run_nosave.txt", "param w = 2\n");
    const Result result = cli({"--config", quiet_config(), "run", model, script});
    CHECK(result.status == kExitOk);
    CHECK(contains(result.out, "unsaved"));
    CHECK(contains(summary(model), "0 parameter(s)"));
}

TEST(shell_run_stops_at_the_first_error_and_names_the_line) {
    const std::string model = new_model("run_error.usm");
    const std::string script =
        write_file("run_error.txt", "param a = 1\nfrobnicate\nparam b = 2\nsave\n");
    const Result result = cli({"--config", quiet_config(), "run", model, script});
    CHECK(result.status == kExitScript);
    CHECK(contains(result.err, "run_error.txt:2"));
    CHECK(contains(result.err, "unknown command"));
    CHECK(contains(summary(model), "0 parameter(s)"));
}

TEST(shell_run_needs_force_to_delete_dependents) {
    const std::string model = new_model("run_force.usm");
    const std::string refused = write_file(
        "run_force_no.txt", "param w = 1\nbox b size=(w, 1, 1)\ndelete w\nsave\n");
    const Result without = cli({"--config", quiet_config(), "run", model, refused});
    CHECK(without.status == kExitScript);
    CHECK(contains(without.err, "force"));

    const std::string accepted = write_file(
        "run_force_yes.txt", "param w = 1\nbox b size=(w, 1, 1)\ndelete w force\nsave\n");
    const Result with = cli({"--config", quiet_config(), "run", model, accepted});
    CHECK(with.status == kExitOk);
    const std::string text = summary(model);
    CHECK(contains(text, "0 parameter(s)"));
    CHECK(contains(text, "0 shape(s)"));
}

TEST(shell_run_stops_at_quit) {
    const std::string model = new_model("run_quit.usm");
    const std::string script = write_file("run_quit.txt", "param a = 1\nsave\nquit\nfrobnicate\n");
    const Result result = cli({"--config", quiet_config(), "run", model, script});
    CHECK(result.status == kExitOk);
    CHECK(contains(summary(model), "1 parameter(s)"));
}

TEST(shell_run_refuses_a_missing_model_or_script) {
    const std::string script = write_file("run_missing.txt", "list\n");
    const Result no_model = cli({"--config", quiet_config(), "run", temp_path("nope.usm"), script});
    CHECK(no_model.status == kExitUsage);
    CHECK(contains(no_model.err, "new"));

    const std::string model = new_model("run_missing.usm");
    const Result no_script =
        cli({"--config", quiet_config(), "run", model, temp_path("no_such_script.txt")});
    CHECK(no_script.status == kExitUsage);
    CHECK(contains(no_script.err, "no_such_script.txt"));
}

TEST(shell_run_and_edit_check_their_arguments) {
    CHECK(cli({"run"}).status == kExitUsage);
    CHECK(cli({"run", "model.usm"}).status == kExitUsage);
    CHECK(cli({"edit"}).status == kExitUsage);
    CHECK(cli({"edit", "a.usm", "b.usm"}).status == kExitUsage);
}

// ---- edit ----

TEST(shell_edit_runs_commands_and_saves) {
    const std::string model = new_model("edit_saves.usm");
    const Result result = cli({"--config", quiet_config(), "edit", model},
                              "param w = 2\nbox\nlist\nsave\nquit\n");
    CHECK(result.status == kExitOk);
    CHECK(contains(result.out, "Created parameter w"));
    CHECK(contains(result.out, "w = 2"));
    CHECK(contains(result.out, "Saved"));
    const std::string text = summary(model);
    CHECK(contains(text, "1 parameter(s)"));
    CHECK(contains(text, "1 shape(s)"));
}

TEST(shell_edit_reports_errors_on_the_error_stream_and_continues) {
    const std::string model = new_model("edit_errors.usm");
    const Result result =
        cli({"--config", quiet_config(), "edit", model}, "frobnicate\nparam w = 1\nquit\nquit\n");
    CHECK(result.status == kExitOk);
    CHECK(contains(result.err, "unknown command"));
    CHECK(contains(result.out, "Created parameter w"));
}

TEST(shell_edit_warns_once_before_quitting_with_unsaved_changes) {
    const std::string model = new_model("edit_quit.usm");
    const Result result =
        cli({"--config", quiet_config(), "edit", model}, "param w = 1\nquit\nquit\n");
    CHECK(result.status == kExitOk);
    CHECK(contains(result.out, "unsaved"));
    CHECK(contains(summary(model), "0 parameter(s)"));
}

TEST(shell_edit_quits_at_once_when_nothing_is_unsaved) {
    const std::string model = new_model("edit_clean.usm");
    const Result result = cli({"--config", quiet_config(), "edit", model}, "quit\n");
    CHECK(result.status == kExitOk);
    CHECK(!contains(result.out, "unsaved"));
}

TEST(shell_edit_asks_before_deleting_dependents) {
    const std::string model = new_model("edit_yes.usm");
    const Result yes = cli({"--config", quiet_config(), "edit", model},
                           "param w = 1\nbox b size=(w, 1, 1)\ndelete w\ny\nsave\nquit\n");
    CHECK(yes.status == kExitOk);
    CHECK(contains(yes.out, "Delete them too"));
    const std::string after_yes = summary(model);
    CHECK(contains(after_yes, "0 parameter(s)"));
    CHECK(contains(after_yes, "0 shape(s)"));

    const std::string other = new_model("edit_no.usm");
    const Result no = cli({"--config", quiet_config(), "edit", other},
                          "param w = 1\nbox b size=(w, 1, 1)\ndelete w\nn\nsave\nquit\n");
    CHECK(no.status == kExitOk);
    CHECK(contains(no.out, "Nothing was deleted"));
    const std::string after_no = summary(other);
    CHECK(contains(after_no, "1 parameter(s)"));
    CHECK(contains(after_no, "1 shape(s)"));
}

TEST(shell_edit_end_of_input_leaves_without_saving) {
    const std::string model = new_model("edit_eof.usm");
    const Result result = cli({"--config", quiet_config(), "edit", model}, "param w = 1\n");
    CHECK(result.status == kExitOk);
    CHECK(contains(result.out, "discarded"));
    CHECK(contains(summary(model), "0 parameter(s)"));
}

TEST(shell_edit_refuses_a_missing_model) {
    const Result result = cli({"--config", quiet_config(), "edit", temp_path("nope_edit.usm")});
    CHECK(result.status == kExitUsage);
    CHECK(contains(result.err, "new"));
}

// ---- --config ----

TEST(shell_config_changes_automatic_names) {
    const std::string config =
        write_file("names_config.json", R"({"name_prefixes": {"box": "Block"}})");
    const std::string model = new_model("config_names.usm");
    const std::string script = write_file("config_names.txt", "box\nsave\n");
    const Result result = cli({"--config", config, "run", model, script});
    CHECK(result.status == kExitOk);
    CHECK(contains(summary(model), "Block1"));
}

TEST(shell_config_problems_are_reported) {
    const std::string model = new_model("config_bad.usm");
    const std::string script = write_file("config_bad.txt", "list\n");

    const Result missing =
        cli({"--config", temp_path("no_such_config.json"), "run", model, script});
    CHECK(missing.status == kExitUsage);
    CHECK(contains(missing.err, "no_such_config.json"));

    const std::string garbage = write_file("garbage_config.json", "not json");
    const Result broken = cli({"--config", garbage, "run", model, script});
    CHECK(broken.status == kExitUsage);

    CHECK(cli({"run", model, script, "--config"}).status == kExitUsage);

    const std::string odd = write_file("odd_config.json", R"({"name_prefixes": {"box": "1x"}})");
    const Result warned = cli({"--config", odd, "run", model, script});
    CHECK(warned.status == kExitOk);
    CHECK(contains(warned.err, "warning"));
}
