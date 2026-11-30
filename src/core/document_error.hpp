#pragma once

#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "core/uuid.hpp"

namespace ultrasimple::core {

enum class DocumentErrorKind {
    DuplicateName,
    AmbiguousName,
    UnknownName,
    UnknownEntity,
    InvalidArgument,
};

class DocumentError : public std::runtime_error {
public:
    DocumentError(DocumentErrorKind kind, std::string message,
                  std::vector<Uuid> candidates = {})
        : std::runtime_error(std::move(message)),
          kind_(kind),
          candidates_(std::move(candidates)) {}

    [[nodiscard]] DocumentErrorKind kind() const noexcept { return kind_; }

    [[nodiscard]] const std::vector<Uuid>& candidates() const noexcept { return candidates_; }

private:
    DocumentErrorKind kind_;
    std::vector<Uuid> candidates_;
};

}  // namespace ultrasimple::core
