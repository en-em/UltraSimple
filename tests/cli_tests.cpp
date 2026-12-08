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

TEST(new_and_check_need_exactly_one_file) {
    for (const char* command : {"new", "check"}) {
        CHECK(run({command}).status == kExitUsage);
        CHECK(run({command, "a.usm", "b.usm"}).status == kExitUsage);
    }
}

TEST(checking_a_missing_file_is_a_usage_error_that_names_the_file) {
    const Run result = run({"check", "this_file_does_not_exist.usm"});
    CHECK(result.status == kExitUsage);
    CHECK(contains(result.err, "this_file_does_not_exist.usm"));
}
