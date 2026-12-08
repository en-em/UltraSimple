#pragma once

#include <filesystem>
#include <string>
#include <string_view>

namespace ultrasimple::io {

// Both throw std::runtime_error with the path in the message on failure.
[[nodiscard]] std::string read_text_file(const std::filesystem::path& path);

// Writes to "<path>.tmp" in the same directory and then renames it over the
// target, so a crash cannot leave a half-written model behind. Where the
// platform refuses to rename over an existing file, the target is removed
// first (the one non-atomic step).
void write_text_file_atomic(const std::filesystem::path& path, std::string_view text);

}  // namespace ultrasimple::io
