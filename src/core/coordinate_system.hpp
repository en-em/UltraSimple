#pragma once

#include <optional>
#include <string>
#include <utility>

#include "core/entity.hpp"

namespace ultrasimple::core {

class CoordinateSystem : public NamedEntity {
public:
    CoordinateSystem(Uuid id, std::string name, std::optional<Uuid> parent)
        : NamedEntity(std::move(id), std::move(name)), parent_(std::move(parent)) {}

    [[nodiscard]] EntityKind kind() const noexcept override {
        return EntityKind::CoordinateSystem;
    }

    [[nodiscard]] const std::optional<Uuid>& parent() const noexcept { return parent_; }

    void set_parent(std::optional<Uuid> parent) { parent_ = std::move(parent); }

    [[nodiscard]] const std::string& transform() const noexcept { return transform_; }

    void set_transform(std::string transform) { transform_ = std::move(transform); }

private:
    std::optional<Uuid> parent_;
    std::string transform_{"identity"};
};

}  // namespace ultrasimple::core
