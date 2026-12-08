#pragma once

#include <string>
#include <string_view>

#include "io/file_data.hpp"

namespace ultrasimple::io {

// Serialises to pretty-printed JSON (2-space indent, keys in alphabetical
// order, trailing newline). The same data always produces the same text.
[[nodiscard]] std::string to_json_text(const FileData& data);

// Parses JSON text. Throws FormatError for invalid JSON, a missing or
// mistyped field, or a version newer than kFormatVersion. Unknown fields are
// ignored. The four entity arrays may be absent and then count as empty.
[[nodiscard]] FileData parse_json_text(std::string_view text);

}  // namespace ultrasimple::io
