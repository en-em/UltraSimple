#pragma once

#include <string>
#include <vector>

#include "core/document.hpp"
#include "io/file_data.hpp"

namespace ultrasimple::io {

// Captures the saved state of a document. Cached evaluation results are not
// part of it; they are recomputed after loading.
//
// Expressions are written in identity form ("@<uuid>" instead of names), so a
// saved model keeps working after any entity is renamed. A name that cannot be
// resolved uniquely (unknown or ambiguous) is written as it stands.
[[nodiscard]] FileData snapshot(const core::Document& document);

struct LoadResult {
    core::Document document;
    // Problems that did not stop loading. An entity that had to be skipped
    // is listed here; saving over the file would drop it, so callers should
    // show these to the user before offering to overwrite.
    std::vector<std::string> warnings;
};

// Builds a document from file data.
//
// Throws FormatError for structural problems (malformed UUID, unknown type
// or kind, unsupported version). Problems with individual entities (duplicate
// ids, dangling references, empty names) are reported as warnings and the
// entity is skipped. Duplicate names are allowed and reported as warnings,
// because hand-edited files must load.
[[nodiscard]] LoadResult build_document(const FileData& data);

}  // namespace ultrasimple::io
