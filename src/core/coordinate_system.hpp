#pragma once

#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "core/entity.hpp"

namespace ultrasimple::core {

// A coordinate system is placed relative to its parent by a shift (x, y, z in
// metres) followed by a rotation (about X, then Y, then Z, in degrees). All
// six components are expressions. "identity" is the all-zero default.
class CoordinateSystem : public NamedEntity {
public:
    CoordinateSystem(Uuid id, std::string name, std::optional<Uuid> parent)
        : NamedEntity(std::move(id), std::move(name)), parent_(std::move(parent)) {}

    [[nodiscard]] EntityKind kind() const noexcept override {
        return EntityKind::CoordinateSystem;
    }

    [[nodiscard]] const std::optional<Uuid>& parent() const noexcept { return parent_; }

    void set_parent(std::optional<Uuid> parent) { parent_ = std::move(parent); }

    [[nodiscard]] const std::vector<std::string>& shift() const noexcept { return shift_; }

    void set_shift(std::vector<std::string> shift) { shift_ = std::move(shift); }

    [[nodiscard]] const std::vector<std::string>& rotate() const noexcept { return rotate_; }

    void set_rotate(std::vector<std::string> rotate) { rotate_ = std::move(rotate); }

private:
    std::optional<Uuid> parent_;
    std::vector<std::string> shift_{"0", "0", "0"};
    std::vector<std::string> rotate_{"0", "0", "0"};
};

}  // namespace ultrasimple::core
