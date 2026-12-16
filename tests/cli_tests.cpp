#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "app/cli.hpp"
#include "test_framework.hpp"

using namespace ultrasimple::app;

namespace {

struct Run {
    int status;
    std::string out;
    std::string err;
};

Run run(const std::vector<std::string>& args) {
    std::ostringstream out;
    std::ostringstream err;
    const int status = run_cli(args, out, err);
    return {status, out.str(), err.str()};
}

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

// A file in the temporary folder that is removed again when the test ends.
class TempFile {
public:
    explicit TempFile(const std::string& name)
        : path_(std::filesystem::temp_directory_path() / ("ultrasimple_cli_" + name + ".usm")) {
        std::filesystem::remove(path_);
    }
    ~TempFile() { std::filesystem::remove(path_); }

    [[nodiscard]] std::string path() const { return path_.string(); }

    void write(const std::string& text) const {
        std::ofstream file(path_);
        file << text;
    }

private:
    std::filesystem::path path_;
};

}  // namespace

TEST(no_arguments_prints_the_version) {
    const Run result = run({});
    CHECK(result.status == kExitOk);
    CHECK(contains(result.out, "UltraSimple"));
    CHECK(contains(result.out, "help"));
}

TEST(version_command_prints_only_the_version) {
    for (const char* command : {"version", "--version"}) {
        const Run result = run({command});
        CHECK(result.status == kExitOk);
        CHECK(contains(result.out, "UltraSimple"));
        CHECK(!contains(result.out, "Usage"));
    }
}

TEST(help_prints_usage) {
    for (const char* command : {"help", "--help", "-h"}) {
        const Run result = run({command});
        CHECK(result.status == kExitOk);
        CHECK(contains(result.out, "Usage"));
        CHECK(contains(result.out, "check"));
        CHECK(contains(result.out, "view"));
        CHECK(result.err.empty());
    }
}

TEST(an_unknown_command_is_a_usage_error) {
    const Run result = run({"frobnicate"});
    CHECK(result.status == kExitUsage);
    CHECK(contains(result.err, "unknown command 'frobnicate'"));
    CHECK(contains(result.err, "Usage"));
    CHECK(result.out.empty());
}

TEST(new_check_and_view_need_exactly_one_file) {
    for (const char* command : {"new", "check", "view"}) {
        CHECK(run({command}).status == kExitUsage);
        CHECK(run({command, "a.usm", "b.usm"}).status == kExitUsage);
    }
}

TEST(checking_a_missing_file_is_a_usage_error_that_names_the_file) {
    const Run result = run({"check", "this_file_does_not_exist.usm"});
    CHECK(result.status == kExitUsage);
    CHECK(contains(result.err, "this_file_does_not_exist.usm"));
}

TEST(viewing_a_missing_file_is_a_usage_error_that_names_the_file) {
    const Run result = run({"view", "this_file_does_not_exist.usm"});
    CHECK(result.status == kExitUsage);
    CHECK(contains(result.err, "this_file_does_not_exist.usm"));
}

TEST(viewing_an_invalid_file_reports_it_like_check) {
    const TempFile file("view_invalid");
    file.write("this is not json");
    const Run result = run({"view", file.path()});
    CHECK(result.status == kExitInvalidFile);
    CHECK(contains(result.err, file.path()));
}

TEST(viewing_a_model_that_does_not_evaluate_reports_it_like_check) {
    const TempFile file("view_broken");
    file.write(
        "{\"format_version\": 1, \"parameters\": [{\"id\": \"00000000000000000000000000000001\", "
        "\"name\": \"a\", \"expr\": \"1 / 0\"}]}");
    const Run result = run({"view", file.path()});
    CHECK(result.status == kExitEvaluation);
    CHECK(contains(result.err, "parameter 'a'"));
}

TEST(a_build_without_the_interface_says_so_after_checking_the_model) {
    if (has_graphical_interface()) {
        return;  // would open a window
    }
    const TempFile file("view_no_ui");
    CHECK(run({"new", file.path()}).status == kExitOk);
    const Run result = run({"view", file.path()});
    CHECK(result.status == kExitUsage);
    CHECK(contains(result.err, "no graphical interface"));
}
