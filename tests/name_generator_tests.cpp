#include <set>
#include <string>

#include "cmd/name_generator.hpp"
#include "test_framework.hpp"

using namespace ultrasimple::cmd;

namespace {

auto taken_in(const std::set<std::string>& names) {
    return [&names](std::string_view name) { return names.count(std::string(name)) != 0; };
}

}  // namespace

TEST(the_first_name_is_prefix_one) {
    const std::set<std::string> none;
    CHECK(generate_name("box", taken_in(none)) == "box1");
}

TEST(taken_names_are_skipped) {
    const std::set<std::string> names{"box1", "box2"};
    CHECK(generate_name("box", taken_in(names)) == "box3");
}

TEST(the_lowest_free_number_is_used) {
    const std::set<std::string> names{"box1", "box3"};
    CHECK(generate_name("box", taken_in(names)) == "box2");
}

TEST(other_prefixes_do_not_interfere) {
    const std::set<std::string> names{"CS1", "param1"};
    CHECK(generate_name("box", taken_in(names)) == "box1");
}

TEST(a_name_that_looks_generated_but_is_taken_by_another_kind_is_skipped) {
    const std::set<std::string> names{"param1"};
    CHECK(generate_name("param", taken_in(names)) == "param2");
}

TEST(numbers_beyond_nine_work) {
    std::set<std::string> names;
    for (int i = 1; i <= 12; ++i) {
        names.insert("box" + std::to_string(i));
    }
    CHECK(generate_name("box", taken_in(names)) == "box13");
}

TEST(default_prefixes) {
    const NamePrefixes prefixes;
    CHECK(prefixes.box == "box");
    CHECK(prefixes.coordinate_system == "CS");
    CHECK(prefixes.parameter == "param");
}

TEST(prefixes_are_chosen_by_kind) {
    const NamePrefixes prefixes;
    const std::set<std::string> none;
    CHECK(generate_name(prefixes, NameKind::Box, taken_in(none)) == "box1");
    CHECK(generate_name(prefixes, NameKind::CoordinateSystem, taken_in(none)) == "CS1");
    CHECK(generate_name(prefixes, NameKind::Parameter, taken_in(none)) == "param1");
}

TEST(custom_prefixes_are_used) {
    NamePrefixes prefixes;
    prefixes.box = "B";
    prefixes.coordinate_system = "frame";
    const std::set<std::string> none;
    CHECK(generate_name(prefixes, NameKind::Box, taken_in(none)) == "B1");
    CHECK(generate_name(prefixes, NameKind::CoordinateSystem, taken_in(none)) == "frame1");
}

TEST(identifier_rules) {
    CHECK(is_identifier("w"));
    CHECK(is_identifier("_x1"));
    CHECK(is_identifier("CS"));
    CHECK(is_identifier("box_1"));
    CHECK(!is_identifier(""));
    CHECK(!is_identifier("1abc"));
    CHECK(!is_identifier("a b"));
    CHECK(!is_identifier("a.b"));
    CHECK(!is_identifier("a-b"));
    CHECK(!is_identifier("a=b"));
}

TEST(a_prefix_must_be_an_identifier) {
    CHECK(is_valid_prefix("box"));
    CHECK(is_valid_prefix("CS"));
    CHECK(is_valid_prefix("_p"));
    CHECK(!is_valid_prefix(""));
    CHECK(!is_valid_prefix("1x"));
    CHECK(!is_valid_prefix("a b"));
    CHECK(!is_valid_prefix("a."));
}

TEST(a_generated_name_is_always_an_identifier) {
    const std::set<std::string> none;
    for (const char* prefix : {"box", "CS", "param", "_x"}) {
        CHECK(is_identifier(generate_name(prefix, taken_in(none))));
    }
}
