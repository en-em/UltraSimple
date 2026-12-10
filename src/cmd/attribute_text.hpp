#pragma once

#include <stdexcept>
#include <string>
#include <string_view>

#include "cmd/command.hpp"

namespace ultrasimple::cmd {

// The arguments of 'attr' or 'unattr' are malformed. The message does not name
// the command; the command parser adds that.
class AttributeSyntaxError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

// `rest` is the text after the word 'attr': "key = value" for an attribute of
// the model, or "shape.key = value" for an attribute of a shape. The shape is
// the part before the first dot, so a shape's key may itself contain dots; a
// model key cannot. The value is the rest of the line, trimmed. A value in
// double quotes keeps leading and trailing spaces; inside quotes, a backslash
// followed by a quote or by another backslash stands for that character.
[[nodiscard]] AttrCommand parse_attr_arguments(std::string_view rest);

// `rest` is the text after the word 'unattr': "key" or "shape.key".
[[nodiscard]] UnattrCommand parse_unattr_arguments(std::string_view rest);

// The text to write after '=' so that parse_attr_arguments gives `value` back.
[[nodiscard]] std::string format_attribute_value(const std::string& value);

}  // namespace ultrasimple::cmd
