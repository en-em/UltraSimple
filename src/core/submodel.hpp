#pragma once

#include <algorithm>
#include <string>
#include <utility>
#include <vector>

#include "core/entity.hpp"
#include "core/uuid.hpp"

namespace ultrasimple::core {

// An override of a parameter of the child model, set in the container
// (PROJECT.md section 8.3, D53). The parameter is named by its id inside the
// child file, so a rename there changes nothing here. `name` is only a label for
// messages. `expression` is written in the container's scope, in identity form.
struct SubmodelOverride {
    Uuid parameter;
    std::string name;
    std::string expression;
    bool operator==(const SubmodelOverride&) const = default;
};

// A shape of the child that the container hides. Hiding is purely visual.
struct SubmodelHide {
    Uuid shape;
    std::string name;
    bool operator==(const SubmodelHide&) const = default;
};

// An instance of another model placed in this one (PROJECT.md section 9.3).
// `path` is stored as written by the user, with '/' separators, and is
// relative to the folder of the file that holds this model. The instance sits
// at the origin of `coordinate_system`. The child's geometry is never stored
// here; it is regenerated from the child's file. The overrides and hides of
// the container are kept here; they never change the child's file.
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

    // --- Overrides, in the order they were made ---
    [[nodiscard]] const std::vector<SubmodelOverride>& overrides() const noexcept {
        return overrides_;
    }

    [[nodiscard]] const SubmodelOverride* find_override(const Uuid& parameter) const {
        const auto it = std::find_if(
            overrides_.begin(), overrides_.end(),
            [&parameter](const SubmodelOverride& item) { return item.parameter == parameter; });
        return it == overrides_.end() ? nullptr : &*it;
    }

    // Sets the override of `parameter`, replacing an earlier one.
    void set_override(Uuid parameter, std::string name, std::string expression) {
        for (SubmodelOverride& item : overrides_) {
            if (item.parameter == parameter) {
                item.name = std::move(name);
                item.expression = std::move(expression);
                return;
            }
        }
        overrides_.push_back({std::move(parameter), std::move(name), std::move(expression)});
    }

    // Returns false if there was no override of `parameter`.
    bool remove_override(const Uuid& parameter) {
        const auto it = std::remove_if(
            overrides_.begin(), overrides_.end(),
            [&parameter](const SubmodelOverride& item) { return item.parameter == parameter; });
        const bool found = it != overrides_.end();
        overrides_.erase(it, overrides_.end());
        return found;
    }

    // --- Hidden shapes, in the order they were hidden ---
    [[nodiscard]] const std::vector<SubmodelHide>& hides() const noexcept { return hides_; }

    [[nodiscard]] bool is_hidden(const Uuid& shape) const {
        return std::any_of(hides_.begin(), hides_.end(),
                           [&shape](const SubmodelHide& item) { return item.shape == shape; });
    }

    // Returns false if the shape was already hidden.
    bool hide(Uuid shape, std::string name) {
        if (is_hidden(shape)) {
            return false;
        }
        hides_.push_back({std::move(shape), std::move(name)});
        return true;
    }

    // Returns false if the shape was not hidden.
    bool show(const Uuid& shape) {
        const auto it = std::remove_if(
            hides_.begin(), hides_.end(),
            [&shape](const SubmodelHide& item) { return item.shape == shape; });
        const bool found = it != hides_.end();
        hides_.erase(it, hides_.end());
        return found;
    }

private:
    std::string path_;
    Uuid coordinate_system_;
    std::vector<SubmodelOverride> overrides_;
    std::vector<SubmodelHide> hides_;
};

}  // namespace ultrasimple::core
