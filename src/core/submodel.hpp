#pragma once

#include <string>
#include <utility>

#include "core/entity.hpp"

namespace ultrasimple::core {

// An instance of another model placed in this one (PROJECT.md section 9.3).
// `path` is stored as written by the user, with '/' separators, and is
// relative to the folder of the file that holds this model. The instance sits
// at the origin of `coordinate_system`. The child's geometry is never stored
// here; it is regenerated from the child's file.
class Submodel : public NamedEntity {
public:
    Submodel(Uuid id, std::string name, std::string path, Uuid system_id)
        : NamedEntity(std::move(id), std::move(name)),
          path_(std::move(path)),
          coordinate_system_(std::move(system_id)) {}

    [[nodiscard]] EntityKind kind() const noexcept override { return EntityKind::Submodel; }

    [[nodiscard]] const std::string& path() const noexcept { return path_; }

    void set_path(std::string path) { path_ = std::move(path); }

    [[nodiscard]] const Uuid& coordinate_system() const noexcept { return coordinate_system_; }

    void set_coordinate_system(Uuid system_id) { coordinate_system_ = std::move(system_id); }

private:
    std::string path_;
    Uuid coordinate_system_;
};

}  // namespace ultrasimple::core
