#include "cmd/appearance.hpp"
#include "test_framework.hpp"

using namespace ultrasimple::cmd;

TEST(color_is_normalised_to_lower_case) {
    CHECK(normalize_color("#FF8800") == std::optional<std::string>("#ff8800"));
    CHECK(normalize_color("#abcdef") == std::optional<std::string>("#abcdef"));
}

TEST(bad_colors_are_rejected) {
    for (const char* text : {"", "red", "#fff", "ff8800", "#gg0000", "#ff88001", "# 12345"}) {
        CHECK(!normalize_color(text).has_value());
    }
}

TEST(opacity_accepts_zero_to_one) {
    CHECK_NEAR(*parse_opacity("0"), 0.0, 1e-12);
    CHECK_NEAR(*parse_opacity("1"), 1.0, 1e-12);
    CHECK_NEAR(*parse_opacity("0.25"), 0.25, 1e-12);
    CHECK_NEAR(*parse_opacity(".5"), 0.5, 1e-12);
}

TEST(bad_opacities_are_rejected) {
    for (const char* text : {"", "2", "-0.1", "1.0001", "half", "0.5x", "nan", "inf"}) {
        CHECK(!parse_opacity(text).has_value());
    }
}
