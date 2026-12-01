#pragma once

#include <string>
#include <utility>

#include "core/uuid.hpp"

namespace ultrasimple::core {

enum class EntityKind { Parameter, Shape, CoordinateSystem, Submodel };

class NamedEntity {
public:
    NamedEntity(Uuid id, std::string name) : id_(std::move(id)), name_(std::move(name)) {}

    NamedEntity(const NamedEntity&) = delete;
    NamedEntity& operator=(const NamedEntity&) = delete;
    NamedEntity(NamedEntity&&) = default;
    NamedEntity& operator=(NamedEntity&&) = default;

    virtual ~NamedEntity() = default;

    [[nodiscard]] const Uuid& id() const noexcept { return id_; }

    [[nodiscard]] const std::string& name() const noexcept { return name_; }

    void rename(std::string name) { name_ = std::move(name); }

    [[nodiscard]] virtual EntityKind kind() const noexcept = 0;

private:
    Uuid id_;
    std::string name_;
};

}  // namespace ultrasimple::core
