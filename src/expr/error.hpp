#pragma once

#include <stdexcept>
#include <string>
#include <utility>

namespace ultrasimple::expr {

enum class ErrorKind {
    Parse,
    UnknownIdentifier,
    DivisionByZero,
    Domain,
    Cycle,
};

class Error : public std::runtime_error {
public:
    Error(ErrorKind kind, std::string message)
        : std::runtime_error(std::move(message)), kind_(kind) {}

    [[nodiscard]] ErrorKind kind() const noexcept { return kind_; }

private:
    ErrorKind kind_;
};

}  // namespace ultrasimple::expr
