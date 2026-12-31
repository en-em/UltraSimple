#include <exception>
#include <string>

#include "core/control.hpp"
#include "core/document.hpp"
#include "io/file_data.hpp"
#include "io/json_format.hpp"
#include "io/snapshot.hpp"
#include "test_framework.hpp"

using ultrasimple::core::Control;
using ultrasimple::core::ControlWidget;
using ultrasimple::core::Document;
using ultrasimple::core::Uuid;
using namespace ultrasimple::io;

namespace {

const std::string kA = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa1";
const std::string kB = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa2";
const std::string kD = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa4";

bool has_warning(const LoadResult& result, const std::string& text) {
    for (const auto& warning : result.warnings) {
        if (warning.find(text) != std::string::npos) {
            return true;
        }
    }
    return false;
}

template <typename Action>
bool throws_format_error(Action action, const std::string& path) {
    try {
        action();
    } catch (const FormatError& error) {
        return error.path() == path;
    }
    return false;
}

template <typename Action>
bool throws_any(Action action) {
    try {
        action();
    } catch (const std::exception&) {
        return true;
    }
    return false;
}

Control pin(const Uuid& parameter, const std::string& name, ControlWidget widget) {
    Control control;
    control.parameter = parameter;
    control.name = name;
    control.widget = widget;
    return control;
}

// A file with the default coordinate system and one parameter, kB.
FileData file_with_parameter() {
    FileData data;
    data.coordinate_systems.push_back({kA, "origin", std::nullopt});
    data.parameters.push_back({kB, "w", "2"});
    return data;
}

}  // namespace

TEST(a_new_document_has_no_controls) {
    const Document document;
    CHECK(document.controls().empty());
    CHECK(snapshot(document).controls.empty());
}

TEST(controls_keep_the_order_they_were_pinned_in) {
    Document document;
    const Uuid w = document.add_parameter("w", "2");
    const Uuid h = document.add_parameter("h", "3");
    document.set_control(pin(h, "h", ControlWidget::Field));
    document.set_control(pin(w, "w", ControlWidget::Slider));
    CHECK(document.controls().size() == 2);
    CHECK(document.controls()[0].parameter == h);
    CHECK(document.controls()[1].parameter == w);
}

TEST(pinning_again_replaces_the_options_and_keeps_the_place) {
    Document document;
    const Uuid w = document.add_parameter("w", "2");
    const Uuid h = document.add_parameter("h", "3");
    document.set_control(pin(w, "w", ControlWidget::Both));
    document.set_control(pin(h, "h", ControlWidget::Both));

    Control again = pin(w, "w", ControlWidget::Slider);
    again.min = 1.0;
    again.max = 9.0;
    document.set_control(again);

    CHECK(document.controls().size() == 2);
    CHECK(document.controls()[0].parameter == w);
    CHECK(document.controls()[0].widget == ControlWidget::Slider);
    CHECK(document.find_control(w)->min.value() == 1.0);
    CHECK(document.find_control(w)->max.value() == 9.0);
}

TEST(a_control_with_min_above_max_or_a_bad_step_is_refused) {
    Document document;
    const Uuid w = document.add_parameter("w", "2");
    Control backwards = pin(w, "w", ControlWidget::Both);
    backwards.min = 5.0;
    backwards.max = 1.0;
    CHECK(throws_any([&] { document.set_control(backwards); }));

    Control flat = pin(w, "w", ControlWidget::Both);
    flat.step = 0.0;
    CHECK(throws_any([&] { document.set_control(flat); }));
    CHECK(document.controls().empty());
}

TEST(removing_a_control_reports_whether_there_was_one) {
    Document document;
    const Uuid w = document.add_parameter("w", "2");
    document.set_control(pin(w, "w", ControlWidget::Both));
    CHECK(document.remove_control(w));
    CHECK(!document.remove_control(w));
    CHECK(document.controls().empty());
}

TEST(removing_a_parameter_removes_its_control) {
    Document document;
    const Uuid w = document.add_parameter("w", "2");
    const Uuid h = document.add_parameter("h", "3");
    document.set_control(pin(w, "w", ControlWidget::Both));
    document.set_control(pin(h, "h", ControlWidget::Both));
    document.remove_entity(w);
    CHECK(document.controls().size() == 1);
    CHECK(document.controls()[0].parameter == h);
}

TEST(a_snapshot_writes_the_current_name_of_the_parameter) {
    Document document;
    const Uuid w = document.add_parameter("w", "2");
    document.set_control(pin(w, "w", ControlWidget::Both));
    document.rename_entity(w, "width");
    const FileData data = snapshot(document);
    CHECK(data.controls.size() == 1);
    CHECK(data.controls[0].id == w.str());
    CHECK(data.controls[0].name == "width");
}

TEST(controls_survive_snapshot_and_build_with_every_option) {
    Document document;
    const Uuid w = document.add_parameter("w", "2");
    const Uuid h = document.add_parameter("h", "3");
    Control first = pin(w, "w", ControlWidget::Slider);
    first.min = 0.0;
    first.max = 10.0;
    first.step = 0.5;
    document.set_control(first);
    document.set_control(pin(h, "h", ControlWidget::Field));

    const FileData data = snapshot(document);
    const LoadResult loaded = build_document(data);
    CHECK(loaded.warnings.empty());
    CHECK(loaded.document.controls().size() == 2);
    CHECK(loaded.document.controls()[0].parameter == w);
    CHECK(loaded.document.controls()[0].widget == ControlWidget::Slider);
    CHECK(loaded.document.controls()[0].min.value() == 0.0);
    CHECK(loaded.document.controls()[0].max.value() == 10.0);
    CHECK(loaded.document.controls()[0].step.value() == 0.5);
    CHECK(loaded.document.controls()[1].widget == ControlWidget::Field);
    CHECK(!loaded.document.controls()[1].min.has_value());
    CHECK(snapshot(loaded.document) == data);
}

TEST(controls_survive_the_json_text) {
    Document document;
    const Uuid w = document.add_parameter("w", "2");
    Control first = pin(w, "w", ControlWidget::Both);
    first.min = -1.5;
    first.step = 0.25;
    document.set_control(first);

    const FileData data = snapshot(document);
    const FileData again = parse_json_text(to_json_text(data));
    CHECK(again == data);
    CHECK(again.controls[0].min.value() == -1.5);
    CHECK(!again.controls[0].max.has_value());
}

TEST(the_controls_array_is_always_written) {
    const std::string text = to_json_text(snapshot(Document()));
    CHECK(text.find("\"controls\": []") != std::string::npos);
}

TEST(a_missing_controls_array_counts_as_empty) {
    const FileData data = parse_json_text("{\"format_version\": 1}");
    CHECK(data.controls.empty());
}

TEST(only_the_id_of_an_entry_is_required_in_the_text) {
    const FileData data = parse_json_text(
        "{\"format_version\": 1, \"controls\": [{\"id\": \"" + kB + "\"}]}");
    CHECK(data.controls.size() == 1);
    CHECK(data.controls[0].widget == "both");
    CHECK(data.controls[0].name.empty());
}

TEST(a_missing_id_is_a_format_error_with_a_path) {
    CHECK(throws_format_error(
        [] {
            (void)parse_json_text(
                "{\"format_version\": 1, \"controls\": [{\"name\": \"w\"}]}");
        },
        "controls[0].id"));
}

TEST(a_min_that_is_not_a_number_is_a_format_error_with_a_path) {
    CHECK(throws_format_error(
        [] {
            (void)parse_json_text("{\"format_version\": 1, \"controls\": [{\"id\": \"" +
                                  kB + "\", \"min\": \"low\"}]}");
        },
        "controls[0].min"));
}

TEST(an_unknown_widget_is_a_format_error_with_a_path) {
    FileData data = file_with_parameter();
    data.controls.push_back({kB, "w", "dial", std::nullopt, std::nullopt, std::nullopt});
    CHECK(throws_format_error([&] { (void)build_document(data); }, "controls[0].widget"));
}

TEST(a_malformed_id_is_a_format_error_with_a_path) {
    FileData data = file_with_parameter();
    data.controls.push_back({"nope", "w", "both", std::nullopt, std::nullopt, std::nullopt});
    CHECK(throws_format_error([&] { (void)build_document(data); }, "controls[0].id"));
}

TEST(min_above_max_is_a_format_error_with_a_path) {
    FileData data = file_with_parameter();
    data.controls.push_back({kB, "w", "both", 5.0, 1.0, std::nullopt});
    CHECK(throws_format_error([&] { (void)build_document(data); }, "controls[0].min"));
}

TEST(a_step_that_is_not_above_zero_is_a_format_error_with_a_path) {
    FileData data = file_with_parameter();
    data.controls.push_back({kB, "w", "both", std::nullopt, std::nullopt, -1.0});
    CHECK(throws_format_error([&] { (void)build_document(data); }, "controls[0].step"));
}

TEST(an_entry_for_a_missing_parameter_is_kept_with_a_warning) {
    FileData data = file_with_parameter();
    data.controls.push_back({kD, "gone", "slider", 0.0, 4.0, std::nullopt});
    const LoadResult loaded = build_document(data);
    CHECK(loaded.document.controls().size() == 1);
    CHECK(has_warning(loaded, "controls[0] 'gone'"));
    CHECK(has_warning(loaded, "no longer exists"));

    const FileData saved = snapshot(loaded.document);
    CHECK(saved.controls.size() == 1);
    CHECK(saved.controls[0].name == "gone");
    CHECK(saved.controls[0].max.value() == 4.0);
}

TEST(a_parameter_pinned_twice_in_a_file_keeps_the_first_entry) {
    FileData data = file_with_parameter();
    data.controls.push_back({kB, "w", "slider", std::nullopt, std::nullopt, std::nullopt});
    data.controls.push_back({kB, "w", "field", std::nullopt, std::nullopt, std::nullopt});
    const LoadResult loaded = build_document(data);
    CHECK(loaded.document.controls().size() == 1);
    CHECK(loaded.document.controls()[0].widget == ControlWidget::Slider);
    CHECK(has_warning(loaded, "controls[1]"));
    CHECK(has_warning(loaded, "twice"));
}
