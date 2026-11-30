#pragma once

#include <optional>
#include <string>
#include <utility>

#include "core/entity.hpp"
#include "expr/ast.hpp"
#include "expr/parser.hpp"

namespace ultrasimple::core {

class Parameter : public NamedEntity {
public:
    Parameter(Uuid id, std::string name, std::string source)
        : NamedEntity(std::move(id), std::move(name)), source_(std::move(source)) {}

    [[nodiscard]] EntityKind kind() const noexcept override { return EntityKind::Parameter; }

    [[nodiscard]] const std::string& source() const noexcept { return source_; }

    void set_source(std::string source) { source_ = std::move(source); }

    [[nodiscard]] expr::ExprPtr parse() const { return expr::parse(source_); }

    [[nodiscard]] bool is_numeric_literal() const noexcept;

    [[nodiscard]] std::optional<double> cached_value() const noexcept { return value_; }

    void set_cached_value(std::optional<double> value) { value_ = value; }

private:
    std::string source_;
    std::optional<double> value_;
};

}  // namespace ultrasimple::core
