#include <string>
#include <variant>

#include "cmd/command_parser.hpp"
#include "test_framework.hpp"

using namespace ultrasimple::cmd;

namespace {

template <typename T>
T parse_as(const std::string& line) {
    const ParseOutcome outcome = parse_line(line);
    if (!outcome.ok() || !outcome.command.has_value() ||
        !std::holds_alternative<T>(*outcome.command)) {
        test::report_failure(__FILE__, __LINE__,
                             "did not parse as the expected command: " + line + " (" +
                                 outcome.error + ")");
        return T{};
    }
    return std::get<T>(*outcome.command);
}

std::string error_of(const std::string& line) {
    const ParseOutcome outcome = parse_line(line);
    if (outcome.ok()) {
        test::report_failure(__FILE__, __LINE__, "expected an error for: " + line);
    }
    return outcome.error;
}

bool contains(const std::string& text, const std::string& part) {
    return text.find(part) != std::string::npos;
}

const Vec3 kOneTwoThree{"1", "2", "3"};

}  // namespace

// ---- blank lines and comments ----

TEST(blank_lines_and_comments_are_not_commands) {
    for (const char* line : {"", "   ", "\t", "// a comment", "   // indented comment", "//"}) {
        const ParseOutcome outcome = parse_line(line);
        CHECK(outcome.ok());
        CHECK(outcome.blank());
    }
}

TEST(a_comment_must_start_the_line) {
    CHECK(!parse_line("list // trailing").ok());
}

TEST(unknown_commands_are_reported_by_name) {
    const std::string error = error_of("frobnicate x");
    CHECK(contains(error, "unknown command 'frobnicate'"));
    CHECK(contains(error, "help"));
}

TEST(a_line_that_does_not_start_with_a_command_is_an_error) {
    CHECK(contains(error_of("= 5"), "expected a command"));
    CHECK(contains(error_of("(1, 2)"), "expected a command"));
}

TEST(commands_are_case_sensitive) {
    CHECK(contains(error_of("BOX"), "unknown command"));
}

// ---- param ----

TEST(param_with_a_name) {
    const ParamCommand command = parse_as<ParamCommand>("param w = 2.5");
    CHECK(command.name == std::optional<std::string>("w"));
    CHECK(command.expression == "2.5");
}

TEST(param_without_a_name_still_needs_equals) {
    const ParamCommand command = parse_as<ParamCommand>("param = w * 2");
    CHECK(!command.name.has_value());
    CHECK(command.expression == "w * 2");
}

TEST(param_expression_keeps_its_spacing_and_functions) {
    const ParamCommand command = parse_as<ParamCommand>("param  h  =  sqrt(w * w + 1) / 2 ");
    CHECK(command.name == std::optional<std::string>("h"));
    CHECK(command.expression == "sqrt(w * w + 1) / 2");
}

TEST(param_expression_may_reference_a_field) {
    CHECK(parse_as<ParamCommand>("param v = box1.width * box1.height").expression ==
          "box1.width * box1.height");
}

TEST(param_requires_equals) {
    CHECK(contains(error_of("param w 2.5"), "missing '='"));
    CHECK(contains(error_of("param w"), "missing '='"));
}

TEST(param_requires_an_expression) {
    CHECK(contains(error_of("param w ="), "missing expression"));
    CHECK(contains(error_of("param ="), "missing expression"));
}

TEST(param_rejects_a_bad_name) {
    CHECK(contains(error_of("param 1w = 2"), "not a valid name"));
    CHECK(contains(error_of("param my w = 2"), "not a valid name"));
    CHECK(contains(error_of("param a.b = 2"), "not a valid name"));
}

TEST(param_rejects_a_double_equals) {
    CHECK(contains(error_of("param w == 2"), "unexpected '='"));
}

// ---- box ----

TEST(a_bare_box_has_nothing_set) {
    const BoxCommand command = parse_as<BoxCommand>("box");
    CHECK(!command.name.has_value());
    CHECK(!command.size.has_value());
    CHECK(!command.position.has_value());
    CHECK(!command.in.has_value());
    CHECK(!command.color.has_value());
    CHECK(!command.opacity.has_value());
}

TEST(box_with_everything) {
    const BoxCommand command =
        parse_as<BoxCommand>("box B1 size=(1, 2, 3) position=(0, 0, w) in=lifted");
    CHECK(command.name == std::optional<std::string>("B1"));
    CHECK(command.size == std::optional<Vec3>(kOneTwoThree));
    CHECK((command.position == std::optional<Vec3>(Vec3{"0", "0", "w"})));
    CHECK(command.in == std::optional<std::string>("lifted"));
}

TEST(box_without_a_name) {
    const BoxCommand command = parse_as<BoxCommand>("box size=(1,2,3)");
    CHECK(!command.name.has_value());
    CHECK(command.size == std::optional<Vec3>(kOneTwoThree));
}

TEST(box_options_may_come_in_any_order) {
    const BoxCommand a = parse_as<BoxCommand>("box in=cs1 position=(1,1,1) size=(2,2,2)");
    const BoxCommand b = parse_as<BoxCommand>("box size=(2,2,2) in=cs1 position=(1,1,1)");
    CHECK(a == b);
}

TEST(box_allows_spaces_around_equals) {
    const BoxCommand command = parse_as<BoxCommand>("box B1 size = (1, 2, 3)");
    CHECK(command.size == std::optional<Vec3>(kOneTwoThree));
}

TEST(box_values_may_be_expressions_with_nested_parentheses) {
    const BoxCommand command =
        parse_as<BoxCommand>("box size=(sqrt(w * 2), (a + b) * 2, max_h / 2)");
    CHECK(command.size.has_value());
    CHECK((*command.size)[0] == "sqrt(w * 2)");
    CHECK((*command.size)[1] == "(a + b) * 2");
    CHECK((*command.size)[2] == "max_h / 2");
}

TEST(box_values_may_be_negative) {
    const BoxCommand command = parse_as<BoxCommand>("box position=(-1, -w, 0)");
    CHECK((*command.position)[0] == "-1");
    CHECK((*command.position)[1] == "-w");
}

TEST(box_needs_exactly_three_values) {
    CHECK(contains(error_of("box size=(1, 2)"), "three comma-separated values"));
    CHECK(contains(error_of("box size=(1, 2, 3, 4)"), "three comma-separated values"));
    CHECK(contains(error_of("box size=()"), "three comma-separated values"));
}

TEST(box_rejects_empty_values) {
    CHECK(contains(error_of("box size=(1, , 3)"), "empty value"));
    CHECK(contains(error_of("box size=(1, 2, )"), "empty value"));
}

TEST(box_size_must_be_in_parentheses) {
    CHECK(contains(error_of("box size=5"), "three values in parentheses"));
}

TEST(box_rejects_unknown_options) {
    const std::string error = error_of("box colour=(1, 2, 3)");
    CHECK(contains(error, "unknown option 'colour'"));
    CHECK(contains(error, "size"));
}

TEST(box_rejects_a_repeated_option) {
    CHECK(contains(error_of("box size=(1,2,3) size=(4,5,6)"), "size given twice"));
    CHECK(contains(error_of("box in=a in=b"), "in given twice"));
}

TEST(box_rejects_a_second_name) {
    CHECK(contains(error_of("box B1 B2"), "unexpected 'B2'"));
}

TEST(box_rejects_a_missing_value) {
    CHECK(contains(error_of("box size="), "missing value"));
    CHECK(contains(error_of("box in="), "missing value"));
}

TEST(box_rejects_a_bad_name) {
    CHECK(contains(error_of("box 1box"), "not a valid name"));
    CHECK(contains(error_of("box B-1"), "not a valid name"));
}

TEST(box_rejects_a_bad_coordinate_system_name) {
    CHECK(contains(error_of("box in=1x"), "not a valid name"));
}

TEST(box_reports_unbalanced_parentheses) {
    CHECK(contains(error_of("box size=(1, 2, 3"), "missing ')'"));
    CHECK(contains(error_of("box size=1, 2, 3)"), "unexpected ')'"));
}

// ---- box appearance ----

TEST(box_color_and_opacity) {
    const BoxCommand command = parse_as<BoxCommand>("box B1 color=#FF8800 opacity=0.25");
    CHECK(command.color == std::optional<std::string>("#ff8800"));
    CHECK(command.opacity.has_value());
    CHECK_NEAR(*command.opacity, 0.25, 1e-12);
}

TEST(box_opacity_limits_are_inclusive) {
    CHECK_NEAR(*parse_as<BoxCommand>("box opacity=0").opacity, 0.0, 1e-12);
    CHECK_NEAR(*parse_as<BoxCommand>("box opacity=1").opacity, 1.0, 1e-12);
    CHECK_NEAR(*parse_as<BoxCommand>("box opacity=.5").opacity, 0.5, 1e-12);
}

TEST(box_rejects_a_bad_color) {
    for (const char* line : {"box color=red", "box color=#fff", "box color=ff8800",
                             "box color=#gg0000", "box color=#ff88001", "box color=(1, 2, 3)"}) {
        CHECK(contains(error_of(line), "color must look like #rrggbb"));
    }
}

TEST(box_rejects_a_bad_opacity) {
    for (const char* line : {"box opacity=2", "box opacity=-0.1", "box opacity=half",
                             "box opacity=0.5x", "box opacity=nan", "box opacity=(1, 2, 3)"}) {
        CHECK(contains(error_of(line), "opacity must be a number from 0 to 1"));
    }
}

TEST(box_rejects_repeated_appearance_options) {
    CHECK(contains(error_of("box color=#000000 color=#ffffff"), "color given twice"));
    CHECK(contains(error_of("box opacity=1 opacity=0"), "opacity given twice"));
}

TEST(box_appearance_combines_with_the_other_options) {
    const BoxCommand command = parse_as<BoxCommand>(
        "box size=(1, 2, 3) opacity=0.5 in=lifted color=#00ff00 position=(0, 0, 1)");
    CHECK(command.size.has_value());
    CHECK(command.position.has_value());
    CHECK(command.in == std::optional<std::string>("lifted"));
    CHECK(command.color == std::optional<std::string>("#00ff00"));
}

TEST(set_color_and_opacity_are_plain_values_for_the_command_layer_to_check) {
    CHECK(std::get<std::string>(parse_as<SetCommand>("set box1.color = #ff0000").value) ==
          "#ff0000");
    CHECK(std::get<std::string>(parse_as<SetCommand>("set box1.opacity = 0.5").value) == "0.5");
}

// ---- cs ----

TEST(a_bare_cs_has_nothing_set) {
    const CoordinateSystemCommand command = parse_as<CoordinateSystemCommand>("cs");
    CHECK(!command.name.has_value());
    CHECK(!command.parent.has_value());
    CHECK(!command.identity);
    CHECK(!command.shift.has_value());
    CHECK(!command.rotate.has_value());
}

TEST(cs_identity) {
    const CoordinateSystemCommand command = parse_as<CoordinateSystemCommand>("cs lifted identity");
    CHECK(command.name == std::optional<std::string>("lifted"));
    CHECK(command.identity);
}

TEST(cs_identity_without_a_name) {
    const CoordinateSystemCommand command = parse_as<CoordinateSystemCommand>("cs identity");
    CHECK(!command.name.has_value());
    CHECK(command.identity);
}

TEST(cs_with_shift_and_rotate) {
    const CoordinateSystemCommand command = parse_as<CoordinateSystemCommand>(
        "cs tilted parent=origin shift=(0, 0, h) rotate=(0, 30, 0)");
    CHECK(command.name == std::optional<std::string>("tilted"));
    CHECK(command.parent == std::optional<std::string>("origin"));
    CHECK((command.shift == std::optional<Vec3>(Vec3{"0", "0", "h"})));
    CHECK((command.rotate == std::optional<Vec3>(Vec3{"0", "30", "0"})));
    CHECK(!command.identity);
}

TEST(cs_shift_and_rotate_are_each_optional) {
    const CoordinateSystemCommand shifted = parse_as<CoordinateSystemCommand>("cs shift=(1,2,3)");
    CHECK(shifted.shift.has_value());
    CHECK(!shifted.rotate.has_value());
    const CoordinateSystemCommand rotated = parse_as<CoordinateSystemCommand>("cs rotate=(1,2,3)");
    CHECK(!rotated.shift.has_value());
    CHECK(rotated.rotate.has_value());
}

TEST(cs_identity_cannot_be_combined_with_shift_or_rotate) {
    CHECK(contains(error_of("cs identity shift=(1,2,3)"), "cannot be combined"));
    CHECK(contains(error_of("cs rotate=(1,2,3) identity"), "cannot be combined"));
}

TEST(cs_rejects_unknown_options_and_repeats) {
    CHECK(contains(error_of("cs scale=(1,1,1)"), "unknown option 'scale'"));
    CHECK(contains(error_of("cs shift=(1,2,3) shift=(1,2,3)"), "shift given twice"));
    CHECK(contains(error_of("cs identity identity"), "identity given twice"));
    CHECK(contains(error_of("cs parent=a parent=b"), "parent given twice"));
}

TEST(cs_rejects_a_name_after_options) {
    CHECK(contains(error_of("cs shift=(1,2,3) lifted"), "unexpected 'lifted'"));
}

TEST(cs_needs_three_values) {
    CHECK(contains(error_of("cs shift=(1, 2)"), "three comma-separated values"));
}

// ---- set ----

TEST(set_a_parameter) {
    const SetCommand command = parse_as<SetCommand>("set w = 4");
    CHECK(command.target == "w");
    CHECK(std::holds_alternative<std::string>(command.value));
    CHECK(std::get<std::string>(command.value) == "4");
}

TEST(set_a_field) {
    const SetCommand command = parse_as<SetCommand>("set box1.height = w * 2");
    CHECK(command.target == "box1.height");
    CHECK(std::get<std::string>(command.value) == "w * 2");
}

TEST(set_a_vector_field) {
    const SetCommand command = parse_as<SetCommand>("set box1.position = (1, 2, w)");
    CHECK(command.target == "box1.position");
    CHECK(std::holds_alternative<Vec3>(command.value));
    CHECK((std::get<Vec3>(command.value) == Vec3{"1", "2", "w"}));
}

TEST(a_parenthesised_scalar_is_not_a_vector) {
    const SetCommand command = parse_as<SetCommand>("set w = (1 + 2) * 3");
    CHECK(std::holds_alternative<std::string>(command.value));
    CHECK(std::get<std::string>(command.value) == "(1 + 2) * 3");
    const SetCommand grouped = parse_as<SetCommand>("set w = (1 + 2)");
    CHECK(std::holds_alternative<std::string>(grouped.value));
}

TEST(a_function_call_with_one_argument_is_a_scalar) {
    const SetCommand command = parse_as<SetCommand>("set w = sqrt(2)");
    CHECK(std::holds_alternative<std::string>(command.value));
}

TEST(set_a_vector_with_the_wrong_count_is_an_error) {
    CHECK(contains(error_of("set box1.size = (1, 2)"), "three comma-separated values"));
}

TEST(set_needs_a_target_and_a_value) {
    CHECK(contains(error_of("set = 4"), "missing target"));
    CHECK(contains(error_of("set w 4"), "missing '='"));
    CHECK(contains(error_of("set w ="), "missing expression"));
}

TEST(set_target_must_be_names_separated_by_dots) {
    CHECK(contains(error_of("set 1a = 1"), "not a valid name"));
    CHECK(contains(error_of("set a. = 1"), "not a valid name"));
    CHECK(contains(error_of("set .a = 1"), "not a valid name"));
}

TEST(set_a_name_inside_a_submodel_keeps_the_whole_path) {
    const SetCommand command = parse_as<SetCommand>("set foo.bar.baz.box1.height = 42");
    CHECK(command.target == "foo.bar.baz.box1.height");
    CHECK(std::get<std::string>(command.value) == "42");
    CHECK(parse_as<SetCommand>("set foo.bar.h = 1").target == "foo.bar.h");
}

TEST(set_a_vector_field_inside_a_submodel) {
    const SetCommand command = parse_as<SetCommand>("set foo.bar.box1.position = (1, 2, w)");
    CHECK(command.target == "foo.bar.box1.position");
    CHECK((std::get<Vec3>(command.value) == Vec3{"1", "2", "w"}));
}

TEST(every_part_of_a_path_in_a_set_target_must_be_a_name) {
    for (const char* line : {"set a..b = 1", "set a.1b.c = 1", "set a.b. = 1", "set a.b.c d = 1",
                             "set a.b-c.d = 1"}) {
        CHECK(contains(error_of(line), "not a valid name"));
    }
}

TEST(a_path_in_the_value_of_set_is_still_just_an_expression) {
    const SetCommand command = parse_as<SetCommand>("set w = foo.bar.h * 2");
    CHECK(command.target == "w");
    CHECK(std::get<std::string>(command.value) == "foo.bar.h * 2");
}

// ---- rename, delete, move, use ----

TEST(rename_command) {
    const RenameCommand command = parse_as<RenameCommand>("rename box1 table");
    CHECK(command.from == "box1");
    CHECK(command.to == "table");
}

TEST(rename_needs_two_valid_names) {
    CHECK(contains(error_of("rename a"), "usage"));
    CHECK(contains(error_of("rename a b c"), "usage"));
    CHECK(contains(error_of("rename a 1b"), "not a valid name"));
    CHECK(contains(error_of("rename a = b"), "unexpected '='"));
}

TEST(delete_and_delete_force) {
    const DeleteCommand plain = parse_as<DeleteCommand>("delete box1");
    CHECK(plain.name == "box1");
    CHECK(!plain.force);
    const DeleteCommand forced = parse_as<DeleteCommand>("delete box1 force");
    CHECK(forced.force);
}

TEST(delete_rejects_other_words) {
    CHECK(contains(error_of("delete box1 now"), "only 'force'"));
    CHECK(contains(error_of("delete"), "usage"));
    CHECK(contains(error_of("delete a b c"), "usage"));
}

TEST(move_command) {
    const MoveCommand command = parse_as<MoveCommand>("move box1 to lifted");
    CHECK(command.shape == "box1");
    CHECK(command.coordinate_system == "lifted");
}

TEST(move_needs_the_word_to) {
    CHECK(contains(error_of("move box1 lifted"), "usage"));
    CHECK(contains(error_of("move box1 into lifted"), "usage"));
    CHECK(contains(error_of("move box1 to"), "usage"));
}

TEST(use_command) {
    CHECK(parse_as<UseCommand>("use lifted").coordinate_system == "lifted");
    CHECK(contains(error_of("use"), "usage"));
    CHECK(contains(error_of("use a b"), "usage"));
}

// ---- commands without arguments ----

TEST(commands_without_arguments) {
    parse_as<ListCommand>("list");
    parse_as<UndoCommand>("undo");
    parse_as<RedoCommand>("redo");
    parse_as<SaveCommand>("save");
    parse_as<QuitCommand>("quit");
    parse_as<HelpCommand>("help");
    parse_as<ListCommand>("  list  ");
}

TEST(commands_without_arguments_reject_arguments) {
    for (const char* line : {"list all", "undo 2", "redo x", "save as", "quit now", "help me"}) {
        CHECK(contains(error_of(line), "takes no arguments"));
    }
}

TEST(surrounding_whitespace_is_ignored) {
    CHECK(parse_as<BoxCommand>("   box   B1   size=(1, 2, 3)   ").name ==
          std::optional<std::string>("B1"));
}

TEST(errors_name_the_command) {
    CHECK(error_of("box size=(1)").rfind("box:", 0) == 0);
    CHECK(error_of("param w").rfind("param:", 0) == 0);
    CHECK(error_of("cs scale=(1,1,1)").rfind("cs:", 0) == 0);
    CHECK(error_of("set 1a = 1").rfind("set:", 0) == 0);
}

TEST(a_script_of_many_lines_parses_line_by_line) {
    const char* script[] = {
        "// a table",
        "param w = 2",
        "param = w / 2",
        "",
        "cs lifted shift=(0, 0, 1)",
        "use lifted",
        "box top size=(w, 1, 0.1) position=(0, 0, 0.7) color=#8b5a2b opacity=0.9",
        "box size=(0.1, 0.1, 0.7)",
        "set top.width = w + 1",
        "rename top table_top",
        "move table_top to origin",
        "delete table_top force",
        "undo",
        "list",
        "save",
        "quit",
    };
    int commands = 0;
    for (const char* line : script) {
        const ParseOutcome outcome = parse_line(line);
        CHECK(outcome.ok());
        if (outcome.command.has_value()) {
            ++commands;
        }
    }
    CHECK(commands == 14);
}
