#include "cmd/attribute_text.hpp"

#include <cctype>
#include <vector>

#include "cmd/name_generator.hpp"

namespace ultrasimple::cmd {
namespace {

constexpr const char* kUsage = "attr shape key = value";

bool is_space(char c) { return std::isspace(static_cast<unsigned char>(c)) != 0; }

std::string trimmed(std::string_view text) {
    std::size_t begin = 0;
    std::size_t end = text.size();
    while (begin < end && is_space(text[begin])) ++begin;
    while (end > begin && is_space(text[end - 1])) --end;
    return std::string(text.substr(begin, end - begin));
}

[[noreturn]] void fail(const std::string& message) { throw AttributeSyntaxError(message); }

void require_shape_name(const std::string& name) {
    if (!is_identifier(name)) {
        fail("'" + name +
             "' is not a valid name (use letters, digits and _, not starting with a digit)");
    }
}

std::string unquoted(const std::string& text) {
    std::string value;
    for (std::size_t i = 1; i < text.size(); ++i) {
        const char c = text[i];
        if (c == '\\') {
            if (i + 1 >= text.size() || (text[i + 1] != '"' && text[i + 1] != '\\')) {
                fail("in a quoted value only \\\" and \\\\ can follow a backslash");
            }
            value += text[++i];
        } else if (c == '"') {
            if (i + 1 != text.size()) {
                fail("unexpected text after the closing quote");
            }
            return value;
        } else {
            value += c;
        }
    }
    fail("missing closing quote");
}

}  // namespace

AttrCommand parse_attr_arguments(std::string_view rest) {
    std::size_t pos = 0;
    const auto skip_spaces = [&] {
        while (pos < rest.size() && is_space(rest[pos])) ++pos;
    };
    const auto read_word = [&] {
        skip_spaces();
        const std::size_t begin = pos;
        while (pos < rest.size() && !is_space(rest[pos]) && rest[pos] != '=') ++pos;
        return std::string(rest.substr(begin, pos - begin));
    };

    const std::string shape = read_word();
    const std::string key = read_word();
    skip_spaces();
    if (shape.empty()) {
        fail(std::string("usage: ") + kUsage);
    }
    if (key.empty()) {
        fail(std::string("missing key (usage: ") + kUsage + ")");
    }
    if (pos >= rest.size() || rest[pos] != '=') {
        fail(std::string("missing '=' (usage: ") + kUsage + ")");
    }
    ++pos;
    const std::string text = trimmed(rest.substr(pos));
    if (text.empty()) {
        fail("missing value after '=' (write \"\" for an empty value)");
    }
    require_shape_name(shape);
    return AttrCommand{shape, key, text.front() == '"' ? unquoted(text) : text};
}

UnattrCommand parse_unattr_arguments(std::string_view rest) {
    std::vector<std::string> words;
    std::size_t pos = 0;
    while (pos < rest.size()) {
        if (is_space(rest[pos])) {
            ++pos;
            continue;
        }
        const std::size_t begin = pos;
        while (pos < rest.size() && !is_space(rest[pos])) ++pos;
        words.emplace_back(rest.substr(begin, pos - begin));
    }
    if (words.size() != 2) {
        fail("usage: unattr shape key");
    }
    require_shape_name(words[0]);
    if (words[1].find('=') != std::string::npos) {
        fail("a key cannot contain '='");
    }
    return UnattrCommand{words[0], words[1]};
}

std::string format_attribute_value(const std::string& value) {
    const bool needs_quotes = value.empty() || is_space(value.front()) ||
                              is_space(value.back()) || value.front() == '"';
    if (!needs_quotes) {
        return value;
    }
    std::string result = "\"";
    for (const char c : value) {
        if (c == '"' || c == '\\') {
            result += '\\';
        }
        result += c;
    }
    result += '"';
    return result;
}

}  // namespace ultrasimple::cmd
