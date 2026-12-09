#include <string>

#include "cmd/config.hpp"
#include "test_framework.hpp"

using namespace ultrasimple::cmd;

namespace {

bool has_warning_about(const Config& config, const std::string& part) {
    for (const std::string& warning : config.warnings) {
        if (warning.find(part) != std::string::npos) {
            return true;
        }
    }
    return false;
}

}  // namespace

TEST(an_empty_config_gives_the_defaults) {
    const Config config = parse_config("{}");
    CHECK(config.name_prefixes == NamePrefixes{});
    CHECK(config.warnings.empty());
}

TEST(prefixes_can_be_overridden) {
    const Config config =
        parse_config(R"({"name_prefixes": {"box": "B", "cs": "frame", "param": "p"}})");
    CHECK(config.name_prefixes.box == "B");
    CHECK(config.name_prefixes.coordinate_system == "frame");
    CHECK(config.name_prefixes.parameter == "p");
    CHECK(config.warnings.empty());
}

TEST(each_prefix_is_optional) {
    const Config config = parse_config(R"({"name_prefixes": {"box": "Block"}})");
    CHECK(config.name_prefixes.box == "Block");
    CHECK(config.name_prefixes.coordinate_system == "CS");
    CHECK(config.name_prefixes.parameter == "param");
}

TEST(an_invalid_prefix_is_ignored_with_a_warning) {
    const Config config = parse_config(R"({"name_prefixes": {"box": "1x", "cs": "my cs"}})");
    CHECK(config.name_prefixes.box == "box");
    CHECK(config.name_prefixes.coordinate_system == "CS");
    CHECK(config.warnings.size() == 2);
    CHECK(has_warning_about(config, "name_prefixes.box"));
    CHECK(has_warning_about(config, "name_prefixes.cs"));
}

TEST(a_non_string_prefix_is_ignored_with_a_warning) {
    const Config config = parse_config(R"({"name_prefixes": {"param": 5}})");
    CHECK(config.name_prefixes.parameter == "param");
    CHECK(has_warning_about(config, "name_prefixes.param"));
}

TEST(unknown_keys_are_ignored_with_a_warning) {
    const Config config = parse_config(R"({"colour": 1, "name_prefixes": {"sphere": "S"}})");
    CHECK(config.name_prefixes == NamePrefixes{});
    CHECK(has_warning_about(config, "colour"));
    CHECK(has_warning_about(config, "sphere"));
}

TEST(name_prefixes_must_be_an_object) {
    const Config config = parse_config(R"({"name_prefixes": "box"})");
    CHECK(config.name_prefixes == NamePrefixes{});
    CHECK(has_warning_about(config, "name_prefixes must be an object"));
}

TEST(text_that_is_not_a_json_object_is_an_error) {
    bool threw_for_garbage = false;
    try {
        (void)parse_config("not json");
    } catch (const ConfigError&) {
        threw_for_garbage = true;
    }
    CHECK(threw_for_garbage);

    bool threw_for_array = false;
    try {
        (void)parse_config("[1, 2]");
    } catch (const ConfigError&) {
        threw_for_array = true;
    }
    CHECK(threw_for_array);
}

TEST(a_missing_config_file_gives_the_defaults_unless_required) {
    const std::filesystem::path missing =
        std::filesystem::temp_directory_path() / "ultrasimple_no_such_config.json";
    std::filesystem::remove(missing);
    CHECK(load_config(missing, false).name_prefixes == NamePrefixes{});
    bool threw = false;
    try {
        (void)load_config(missing, true);
    } catch (const ConfigError&) {
        threw = true;
    }
    CHECK(threw);
}
