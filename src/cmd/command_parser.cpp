#include "cmd/command_parser.hpp"

#include <cctype>
#include <cmath>
#include <cstdlib>
#include <vector>

#include "cmd/attribute_text.hpp"
#include "cmd/name_generator.hpp"

namespace ultrasimple::cmd {
namespace {

struct ParseError {
    std::string message;
};

[[noreturn]] void fail(const std::string& verb, const std::string& message) {
    throw ParseError{verb.empty() ? message : verb + ": " + message};
}

enum class TokenKind { Word, Equals, Group };

struct Token {
    TokenKind kind;
    std::string text;
};

bool is_space(char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }

bool is_word_char(char c) {
    const auto u = static_cast<unsigned char>(c);
    return std::isalnum(u) != 0 || u == '_';
}

std::string trim(std::string_view text) {
    std::size_t begin = 0;
    std::size_t end = text.size();
    while (begin < end && is_space(text[begin])) ++begin;
    while (end > begin && is_space(text[end - 1])) --end;
    return std::string(text.substr(begin, end - begin));
}

// Splits into words, '=' signs and balanced parenthesised groups. Whitespace
// inside a group is kept, so "size=(1, 2, 3)" is a word, '=' and a group.
std::vector<Token> tokenize(std::string_view text, const std::string& verb) {
    std::vector<Token> tokens;
    std::size_t i = 0;
    while (i < text.size()) {
        const char c = text[i];
        if (is_space(c)) {
            ++i;
        } else if (c == '=') {
            tokens.push_back({TokenKind::Equals, "="});
            ++i;
        } else if (c == ')') {
            fail(verb, "unexpected ')'");
        } else if (c == '(') {
            int depth = 0;
            std::size_t j = i;
            for (; j < text.size(); ++j) {
                if (text[j] == '(') {
                    ++depth;
                } else if (text[j] == ')') {
                    --depth;
                    if (depth == 0) {
                        break;
                    }
                }
            }
            if (j >= text.size()) {
                fail(verb, "missing ')'");
            }
            tokens.push_back({TokenKind::Group, std::string(text.substr(i, j - i + 1))});
            i = j + 1;
        } else {
            std::size_t j = i;
            while (j < text.size() && !is_space(text[j]) && text[j] != '=' && text[j] != '(' &&
                   text[j] != ')') {
                ++j;
            }
            tokens.push_back({TokenKind::Word, std::string(text.substr(i, j - i))});
            i = j;
        }
    }
    return tokens;
}

void check_name(const std::string& verb, const std::string& text) {
    if (!is_identifier(text)) {
        fail(verb, "'" + text +
                       "' is not a valid name (use letters, digits and _, not starting with a "
                       "digit)");
    }
}

// A path of names separated by dots: name, name.field, or a path through
// submodels such as foo.bar.box1.height. Which part is which is decided against
// the model, not here.
void check_path(const std::string& verb, const std::string& path) {
    for (std::size_t start = 0;;) {
        const std::size_t dot = path.find('.', start);
        if (dot == std::string::npos) {
            check_name(verb, path.substr(start));
            return;
        }
        check_name(verb, path.substr(start, dot - start));
        start = dot + 1;
    }
}

// Splits the text between the outer parentheses at top-level commas.
std::vector<std::string> split_top_level(std::string_view inner) {
    std::vector<std::string> parts;
    int depth = 0;
    std::size_t start = 0;
    for (std::size_t i = 0; i < inner.size(); ++i) {
        if (inner[i] == '(') {
            ++depth;
        } else if (inner[i] == ')') {
            --depth;
        } else if (inner[i] == ',' && depth == 0) {
            parts.push_back(trim(inner.substr(start, i - start)));
            start = i + 1;
        }
    }
    parts.push_back(trim(inner.substr(start)));
    return parts;
}

// `group` is a balanced "( ... )".
Vec3 parse_vec3(const std::string& group, const std::string& verb, const std::string& what) {
    const std::vector<std::string> parts =
        split_top_level(std::string_view(group).substr(1, group.size() - 2));
    if (parts.size() != 3) {
        fail(verb, what + " needs three comma-separated values, for example (1, 2, 3)");
    }
    for (const std::string& part : parts) {
        if (part.empty()) {
            fail(verb, what + " has an empty value");
        }
    }
    return Vec3{parts[0], parts[1], parts[2]};
}

// True if the whole text is one parenthesised group.
bool is_single_group(const std::string& text) {
    if (text.empty() || text.front() != '(') {
        return false;
    }
    int depth = 0;
    for (std::size_t i = 0; i < text.size(); ++i) {
        if (text[i] == '(') {
            ++depth;
        } else if (text[i] == ')') {
            --depth;
            if (depth == 0) {
                return i + 1 == text.size();
            }
        }
    }
    return false;
}

std::vector<std::string> words_only(std::string_view rest, const std::string& verb) {
    std::vector<std::string> words;
    for (const Token& token : tokenize(rest, verb)) {
        if (token.kind != TokenKind::Word) {
            fail(verb, "unexpected '" + token.text + "'");
        }
        words.push_back(token.text);
    }
    return words;
}

void split_assignment(std::string_view rest, const std::string& verb, const std::string& usage,
                      std::string& left, std::string& right) {
    const std::size_t equals = rest.find('=');
    if (equals == std::string_view::npos) {
        fail(verb, "missing '=' (usage: " + usage + ")");
    }
    left = trim(rest.substr(0, equals));
    right = trim(rest.substr(equals + 1));
    if (right.empty()) {
        fail(verb, "missing expression after '=' (usage: " + usage + ")");
    }
    if (right.front() == '=') {
        fail(verb, "unexpected '=' (usage: " + usage + ")");
    }
}

ParamCommand parse_param(std::string_view rest) {
    std::string left;
    std::string right;
    split_assignment(rest, "param", "param [name] = expression", left, right);
    ParamCommand command;
    if (!left.empty()) {
        check_name("param", left);
        command.name = left;
    }
    command.expression = right;
    return command;
}

SetCommand parse_set(std::string_view rest) {
    std::string left;
    std::string right;
    split_assignment(rest, "set", "set target = expression", left, right);
    if (left.empty()) {
        fail("set", "missing target (usage: set target = expression)");
    }
    check_path("set", left);

    SetCommand command;
    command.target = left;
    if (is_single_group(right) && split_top_level(std::string_view(right).substr(
                                      1, right.size() - 2)).size() > 1) {
        command.value = parse_vec3(right, "set", "the value");
    } else {
        command.value = right;
    }
    return command;
}

// set! path = expression: an override of a parameter or a dimension of a child.
OverrideCommand parse_override(std::string_view rest) {
    const std::string usage = "set! submodel.target = expression";
    std::string left;
    std::string right;
    split_assignment(rest, "set!", usage, left, right);
    if (left.empty()) {
        fail("set!", "missing target (usage: " + usage + ")");
    }
    check_path("set!", left);
    if (left.find('.') == std::string::npos) {
        fail("set!", "'" + left +
                         "' does not pass through a submodel; use 'set " + left +
                         " = ...' to change a value of this model");
    }
    if (is_single_group(right) && split_top_level(std::string_view(right).substr(
                                      1, right.size() - 2)).size() > 1) {
        fail("set!", "an override takes one expression; override a dimension with its field "
                     "name, for example set! leg.foot.width = 2");
    }
    return OverrideCommand{left, right};
}

// One path, for unset!, hide and show.
std::string parse_path_argument(std::string_view rest, const std::string& verb) {
    const std::vector<std::string> words = words_only(rest, verb);
    if (words.size() != 1) {
        fail(verb, "usage: " + verb + " submodel.target");
    }
    check_path(verb, words[0]);
    return words[0];
}

// Reads "key = value" at tokens[i]; returns the value token and advances i.
Token read_option(const std::vector<Token>& tokens, std::size_t& i, const std::string& verb) {
    const Token& key = tokens[i];
    if (key.kind != TokenKind::Word) {
        fail(verb, "unexpected '" + key.text + "'");
    }
    if (i + 1 >= tokens.size() || tokens[i + 1].kind != TokenKind::Equals) {
        fail(verb, "unexpected '" + key.text + "' (options look like size=(1, 2, 3))");
    }
    if (i + 2 >= tokens.size() || tokens[i + 2].kind == TokenKind::Equals) {
        fail(verb, "missing value after '" + key.text + "='");
    }
    const Token value = tokens[i + 2];
    i += 3;
    return value;
}

Vec3 group_option(const Token& value, const std::string& verb, const std::string& key) {
    if (value.kind != TokenKind::Group) {
        fail(verb, key + " needs three values in parentheses, for example " + key +
                       "=(1, 2, 3)");
    }
    return parse_vec3(value.text, verb, key);
}

std::string name_option(const Token& value, const std::string& verb, const std::string& key) {
    if (value.kind != TokenKind::Word) {
        fail(verb, key + " needs a name");
    }
    check_name(verb, value.text);
    return value.text;
}

std::string color_option(const Token& value, const std::string& verb) {
    const std::string& text = value.text;
    bool good = value.kind == TokenKind::Word && text.size() == 7 && text[0] == '#';
    for (std::size_t i = 1; good && i < text.size(); ++i) {
        good = std::isxdigit(static_cast<unsigned char>(text[i])) != 0;
    }
    if (!good) {
        fail(verb, "color must look like #rrggbb, for example color=#ff8800");
    }
    std::string lower = text;
    for (char& c : lower) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return lower;
}

double opacity_option(const Token& value, const std::string& verb) {
    if (value.kind == TokenKind::Word) {
        char* end = nullptr;
        const double number = std::strtod(value.text.c_str(), &end);
        if (end != value.text.c_str() && *end == '\0' && number >= 0.0 && number <= 1.0) {
            return number;
        }
    }
    fail(verb, "opacity must be a number from 0 to 1, for example opacity=0.5");
}

// A plain number, such as min=-2.5.
double number_option(const Token& value, const std::string& verb, const std::string& key) {
    if (value.kind == TokenKind::Word) {
        char* end = nullptr;
        const double number = std::strtod(value.text.c_str(), &end);
        if (end != value.text.c_str() && *end == '\0' && std::isfinite(number)) {
            return number;
        }
    }
    fail(verb, key + " must be a number, for example " + key + "=1.5");
}

bool starts_with_name(const std::vector<Token>& tokens) {
    return !tokens.empty() && tokens[0].kind == TokenKind::Word &&
           !(tokens.size() > 1 && tokens[1].kind == TokenKind::Equals);
}

BoxCommand parse_box(std::string_view rest) {
    const std::vector<Token> tokens = tokenize(rest, "box");
    BoxCommand command;
    std::size_t i = 0;
    if (starts_with_name(tokens)) {
        check_name("box", tokens[0].text);
        command.name = tokens[0].text;
        i = 1;
    }
    while (i < tokens.size()) {
        const std::string key = tokens[i].text;
        const Token value = read_option(tokens, i, "box");
        if (key == "size") {
            if (command.size) fail("box", "size given twice");
            command.size = group_option(value, "box", key);
        } else if (key == "position") {
            if (command.position) fail("box", "position given twice");
            command.position = group_option(value, "box", key);
        } else if (key == "in") {
            if (command.in) fail("box", "in given twice");
            command.in = name_option(value, "box", key);
        } else if (key == "color") {
            if (command.color) fail("box", "color given twice");
            command.color = color_option(value, "box");
        } else if (key == "opacity") {
            if (command.opacity) fail("box", "opacity given twice");
            command.opacity = opacity_option(value, "box");
        } else {
            fail("box", "unknown option '" + key +
                            "' (expected size, position, in, color or opacity)");
        }
    }
    return command;
}

CoordinateSystemCommand parse_cs(std::string_view rest) {
    const std::vector<Token> tokens = tokenize(rest, "cs");
    CoordinateSystemCommand command;
    std::size_t i = 0;
    if (starts_with_name(tokens) && tokens[0].text != "identity") {
        check_name("cs", tokens[0].text);
        command.name = tokens[0].text;
        i = 1;
    }
    while (i < tokens.size()) {
        if (tokens[i].kind == TokenKind::Word && tokens[i].text == "identity" &&
            !(i + 1 < tokens.size() && tokens[i + 1].kind == TokenKind::Equals)) {
            if (command.identity) fail("cs", "identity given twice");
            command.identity = true;
            ++i;
            continue;
        }
        const std::string key = tokens[i].text;
        const Token value = read_option(tokens, i, "cs");
        if (key == "parent") {
            if (command.parent) fail("cs", "parent given twice");
            command.parent = name_option(value, "cs", key);
        } else if (key == "shift") {
            if (command.shift) fail("cs", "shift given twice");
            command.shift = group_option(value, "cs", key);
        } else if (key == "rotate") {
            if (command.rotate) fail("cs", "rotate given twice");
            command.rotate = group_option(value, "cs", key);
        } else {
            fail("cs", "unknown option '" + key +
                           "' (expected parent, identity, shift or rotate)");
        }
    }
    if (command.identity && (command.shift || command.rotate)) {
        fail("cs", "identity cannot be combined with shift or rotate");
    }
    return command;
}

// A word of a 'sub' or 'open' command: plain, or in double quotes (a backslash
// before a quote or before another backslash stands for that character).
struct SubWord {
    std::string text;
    bool quoted{false};
};

std::vector<SubWord> split_sub_words(std::string_view text, const std::string& verb) {
    std::vector<SubWord> words;
    std::size_t i = 0;
    while (i < text.size()) {
        if (is_space(text[i])) {
            ++i;
            continue;
        }
        SubWord word;
        if (text[i] == '"') {
            word.quoted = true;
            ++i;
            bool closed = false;
            while (i < text.size()) {
                const char c = text[i];
                if (c == '\\' && i + 1 < text.size() && (text[i + 1] == '"' || text[i + 1] == '\\')) {
                    word.text += text[i + 1];
                    i += 2;
                } else if (c == '"') {
                    closed = true;
                    ++i;
                    break;
                } else {
                    word.text += c;
                    ++i;
                }
            }
            if (!closed) {
                fail(verb, "missing closing quote");
            }
            if (i < text.size() && !is_space(text[i])) {
                fail(verb, "unexpected text after the closing quote");
            }
        } else {
            while (i < text.size() && !is_space(text[i])) {
                word.text += text[i];
                ++i;
            }
        }
        words.push_back(std::move(word));
    }
    return words;
}

SubCommand parse_sub(std::string_view rest) {
    const std::string usage = "usage: sub name [path] [in=coordinate_system]";
    const std::vector<SubWord> words = split_sub_words(rest, "sub");
    if (words.empty()) {
        fail("sub", usage);
    }
    if (words[0].quoted) {
        fail("sub", "the name must not be in quotes (" + usage + ")");
    }
    check_name("sub", words[0].text);

    SubCommand command;
    command.name = words[0].text;
    for (std::size_t i = 1; i < words.size(); ++i) {
        const SubWord& word = words[i];
        if (!word.quoted && word.text.compare(0, 3, "in=") == 0) {
            if (command.in) fail("sub", "in given twice");
            const std::string value = word.text.substr(3);
            check_name("sub", value);
            command.in = value;
        } else if (!command.path.has_value()) {
            command.path = word.text;
        } else {
            fail("sub", "unexpected '" + word.text + "' (" + usage + ")");
        }
    }
    return command;
}

// open name_or_path: one word, quoted if a path has spaces. Whether it is a
// submodel name or a file is decided against the model when the command runs.
OpenCommand parse_open(std::string_view rest) {
    const std::string usage = "usage: open submodel[.submodel...] | open path";
    const std::vector<SubWord> words = split_sub_words(rest, "open");
    if (words.empty()) {
        fail("open", usage);
    }
    if (words.size() > 1) {
        fail("open", "unexpected '" + words[1].text + "' (" + usage +
                         "; put a path with spaces in double quotes)");
    }
    if (words[0].text.empty()) {
        fail("open", "the name or path is empty (" + usage + ")");
    }
    return OpenCommand{words[0].text};
}

// pin name [min=number] [max=number] [step=number] [slider|field|both]
PinCommand parse_pin(std::string_view rest) {
    const std::string usage = "usage: pin name [min=number] [max=number] [step=number] "
                              "[slider|field|both]";
    const std::vector<Token> tokens = tokenize(rest, "pin");
    if (!starts_with_name(tokens)) {
        fail("pin", usage);
    }
    check_name("pin", tokens[0].text);

    PinCommand command;
    command.name = tokens[0].text;
    std::size_t i = 1;
    while (i < tokens.size()) {
        const bool is_option = i + 1 < tokens.size() && tokens[i + 1].kind == TokenKind::Equals;
        if (tokens[i].kind == TokenKind::Word && !is_option) {
            const std::string word = tokens[i].text;
            if (word != "slider" && word != "field" && word != "both") {
                fail("pin", "unknown option '" + word +
                                "' (expected min=, max=, step=, slider, field or both)");
            }
            if (command.widget.has_value()) {
                fail("pin", "the widget is given twice");
            }
            command.widget = word;
            ++i;
            continue;
        }
        const std::string key = tokens[i].text;
        const Token value = read_option(tokens, i, "pin");
        if (key == "min") {
            if (command.min) fail("pin", "min given twice");
            command.min = number_option(value, "pin", key);
        } else if (key == "max") {
            if (command.max) fail("pin", "max given twice");
            command.max = number_option(value, "pin", key);
        } else if (key == "step") {
            if (command.step) fail("pin", "step given twice");
            command.step = number_option(value, "pin", key);
        } else {
            fail("pin", "unknown option '" + key + "' (expected min, max or step)");
        }
    }
    if (command.min.has_value() && command.max.has_value() && *command.min > *command.max) {
        fail("pin", "min is above max");
    }
    if (command.step.has_value() && !(*command.step > 0.0)) {
        fail("pin", "step must be above 0");
    }
    return command;
}

UnpinCommand parse_unpin(std::string_view rest) {
    const std::vector<std::string> words = words_only(rest, "unpin");
    if (words.size() != 1) {
        fail("unpin", "usage: unpin name");
    }
    check_name("unpin", words[0]);
    return UnpinCommand{words[0]};
}

AttrCommand parse_attr(std::string_view rest) {
    try {
        return parse_attr_arguments(rest);
    } catch (const AttributeSyntaxError& error) {
        fail("attr", error.what());
    }
}

UnattrCommand parse_unattr(std::string_view rest) {
    try {
        return parse_unattr_arguments(rest);
    } catch (const AttributeSyntaxError& error) {
        fail("unattr", error.what());
    }
}

RenameCommand parse_rename(std::string_view rest) {
    const std::vector<std::string> words = words_only(rest, "rename");
    if (words.size() != 2) {
        fail("rename", "usage: rename old new");
    }
    check_name("rename", words[0]);
    check_name("rename", words[1]);
    return RenameCommand{words[0], words[1]};
}

DeleteCommand parse_delete(std::string_view rest) {
    const std::vector<std::string> words = words_only(rest, "delete");
    if (words.empty() || words.size() > 2) {
        fail("delete", "usage: delete name [force]");
    }
    check_name("delete", words[0]);
    DeleteCommand command;
    command.name = words[0];
    if (words.size() == 2) {
        if (words[1] != "force") {
            fail("delete", "unexpected '" + words[1] + "' (only 'force' is allowed)");
        }
        command.force = true;
    }
    return command;
}

MoveCommand parse_move(std::string_view rest) {
    const std::vector<std::string> words = words_only(rest, "move");
    if (words.size() != 3 || words[1] != "to") {
        fail("move", "usage: move shape to coordinate_system");
    }
    check_name("move", words[0]);
    check_name("move", words[2]);
    return MoveCommand{words[0], words[2]};
}

UseCommand parse_use(std::string_view rest) {
    const std::vector<std::string> words = words_only(rest, "use");
    if (words.size() != 1) {
        fail("use", "usage: use coordinate_system");
    }
    check_name("use", words[0]);
    return UseCommand{words[0]};
}

// edit [path]: the path is a chain of submodel names, checked against the model
// when the command runs.
EditCommand parse_edit(std::string_view rest) {
    const std::vector<std::string> words = words_only(rest, "edit");
    if (words.size() > 1) {
        fail("edit", "usage: edit [submodel[.submodel...]]");
    }
    EditCommand command;
    if (!words.empty()) {
        check_path("edit", words[0]);
        command.path = words[0];
    }
    return command;
}

void require_no_arguments(std::string_view rest, const std::string& verb) {
    if (!trim(rest).empty()) {
        fail(verb, "takes no arguments");
    }
}

Command parse_command(const std::string& verb, std::string_view rest) {
    if (verb == "param") return parse_param(rest);
    if (verb == "box") return parse_box(rest);
    if (verb == "cs") return parse_cs(rest);
    if (verb == "sub") return parse_sub(rest);
    if (verb == "set") return parse_set(rest);
    if (verb == "set!") return parse_override(rest);
    if (verb == "unset!") return UnsetCommand{parse_path_argument(rest, verb)};
    if (verb == "hide") return HideCommand{parse_path_argument(rest, verb)};
    if (verb == "show") return ShowCommand{parse_path_argument(rest, verb)};
    if (verb == "attr") return parse_attr(rest);
    if (verb == "unattr") return parse_unattr(rest);
    if (verb == "rename") return parse_rename(rest);
    if (verb == "delete") return parse_delete(rest);
    if (verb == "move") return parse_move(rest);
    if (verb == "use") return parse_use(rest);
    if (verb == "edit") return parse_edit(rest);
    if (verb == "open") return parse_open(rest);
    if (verb == "pin") return parse_pin(rest);
    if (verb == "unpin") return parse_unpin(rest);
    if (verb == "list" || verb == "undo" || verb == "redo" || verb == "save" ||
        verb == "quit" || verb == "help") {
        require_no_arguments(rest, verb);
        if (verb == "list") return ListCommand{};
        if (verb == "undo") return UndoCommand{};
        if (verb == "redo") return RedoCommand{};
        if (verb == "save") return SaveCommand{};
        if (verb == "quit") return QuitCommand{};
        return HelpCommand{};
    }
    fail("", "unknown command '" + verb + "' (type 'help' for the list of commands)");
}

}  // namespace

ParseOutcome parse_line(std::string_view line) {
    try {
        const std::string text = trim(line);
        if (text.empty() || text.compare(0, 2, "//") == 0) {
            return {};
        }
        std::size_t length = 0;
        while (length < text.size() && is_word_char(text[length])) {
            ++length;
        }
        if (length == 0) {
            fail("", "expected a command, found '" + text.substr(0, 1) + "'");
        }
        std::string verb = text.substr(0, length);
        // 'set!' and 'unset!' end in an exclamation mark.
        if ((verb == "set" || verb == "unset") && length < text.size() && text[length] == '!') {
            verb += '!';
            ++length;
        }
        return ParseOutcome{parse_command(verb, std::string_view(text).substr(length)), {}};
    } catch (const ParseError& error) {
        return ParseOutcome{std::nullopt, error.message};
    }
}

}  // namespace ultrasimple::cmd
