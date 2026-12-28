#include <string>
#include <variant>

#include "cmd/command_parser.hpp"
#include "test_framework.hpp"

using namespace ultrasimple::cmd;

namespace {

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

template <typename T>
const T* as(const ParseOutcome& outcome) {
    if (!outcome.command.has_value()) {
        return nullptr;
    }
    return std::get_if<T>(&*outcome.command);
}

}  // namespace

TEST(edit_parses_a_path_through_submodels) {
    const ParseOutcome outcome = parse_line("edit mid.baz");
    CHECK(outcome.ok());
    const EditCommand* command = as<EditCommand>(outcome);
    CHECK(command != nullptr);
    if (command != nullptr) {
        CHECK(command->path.has_value());
        CHECK(command->path.value_or("") == "mid.baz");
    }
}

TEST(edit_parses_a_single_submodel_name) {
    const ParseOutcome outcome = parse_line("edit foo");
    CHECK(outcome.ok());
    const EditCommand* command = as<EditCommand>(outcome);
    CHECK(command != nullptr);
    if (command != nullptr) {
        CHECK(command->path.value_or("") == "foo");
    }
}

TEST(edit_without_a_path_goes_back_to_the_viewed_model) {
    const ParseOutcome outcome = parse_line("edit");
    CHECK(outcome.ok());
    const EditCommand* command = as<EditCommand>(outcome);
    CHECK(command != nullptr);
    if (command != nullptr) {
        CHECK(!command->path.has_value());
    }
}

TEST(edit_refuses_extra_and_malformed_arguments) {
    CHECK(!parse_line("edit a b").ok());
    CHECK(!parse_line("edit 1a").ok());
    CHECK(!parse_line("edit a..b").ok());
    CHECK(!parse_line("edit a.").ok());
    CHECK(!parse_line("edit a = 1").ok());
    CHECK(contains(parse_line("edit a b").error, "usage"));
}
