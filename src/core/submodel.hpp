#pragma once

#include <algorithm>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "core/entity.hpp"
#include "core/reference.hpp"
#include "core/uuid.hpp"

namespace ultrasimple::core {

// A target of an override or a hide is a path that starts inside the instance
// it is stored in. It is made of identities only, so renames never break it:
// the ids of the instances to pass through (child, grandchild, ...), then the id
// of the entity. For a dimension of a shape the last segment is the field name.
//
//   @<parameter>                        a parameter of the child
//   @<instance>.@<instance>.@<parameter>  a parameter of a grandchild
//   @<shape>.width                      a dimension of a shape of the child
//   @<instance>.@<shape>                a shape of the grandchild (for a hide)

// True for a non-empty path made of identities only.
[[nodiscard]] inline bool is_entity_path(const Reference& target) {
    if (target.empty()) {
        return false;
    }
    return std::all_of(target.segments().begin(), target.segments().end(),
                       [](const Reference::Segment& segment) { return segment.is_identity(); });
}

// True for identities followed by one field name, with at least one identity.
[[nodiscard]] inline bool is_field_path(const Reference& target) {
    if (target.size() < 2 || target.last().is_identity() || target.last().name.empty()) {
        return false;
    }
    const auto& segments = target.segments();
    return std::all_of(segments.begin(), segments.end() - 1,
                       [](const Reference::Segment& segment) { return segment.is_identity(); });
}

// An override set in the container (PROJECT.md section 8.3, D53). `name` is
// only a label for messages, such as "inner.k". `expression` is written in the
// container's scope, in identity form.
struct SubmodelOverride {
    Reference target;
    std::string name;
    std::string expression;
    bool operator==(const SubmodelOverride&) const = default;
};

// A shape somewhere below the instance that the container hides. Hiding is
// purely visual.
struct SubmodelHide {
    Reference target;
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

    [[nodiscard]] const SubmodelOverride* find_override(const Reference& target) const {
        const auto it = std::find_if(
            overrides_.begin(), overrides_.end(),
            [&target](const SubmodelOverride& item) { return item.target == target; });
        return it == overrides_.end() ? nullptr : &*it;
    }

    // Sets the override of `target`, replacing an earlier one. Throws
    // std::invalid_argument unless the target is an entity path or a field path.
    void set_override(Reference target, std::string name, std::string expression) {
        if (!is_entity_path(target) && !is_field_path(target)) {
            throw std::invalid_argument("not a valid override target: " + target.to_string());
        }
        for (SubmodelOverride& item : overrides_) {
            if (item.target == target) {
                item.name = std::move(name);
                item.expression = std::move(expression);
                return;
            }
        }
        overrides_.push_back({std::move(target), std::move(name), std::move(expression)});
    }

    // Returns false if there was no override of `target`.
    bool remove_override(const Reference& target) {
        const auto it = std::remove_if(
            overrides_.begin(), overrides_.end(),
            [&target](const SubmodelOverride& item) { return item.target == target; });
        const bool found = it != overrides_.end();
        overrides_.erase(it, overrides_.end());
        return found;
    }

    // --- Hidden shapes, in the order they were hidden ---
    [[nodiscard]] const std::vector<SubmodelHide>& hides() const noexcept { return hides_; }

    [[nodiscard]] bool is_hidden(const Reference& target) const {
        return std::any_of(hides_.begin(), hides_.end(), [&target](const SubmodelHide& item) {
            return item.target == target;
        });
    }

    // Returns false if the shape was already hidden. Throws std::invalid_argument
    // unless the target is an entity path.
    bool hide(Reference target, std::string name) {
        if (!is_entity_path(target)) {
            throw std::invalid_argument("not a valid hide target: " + target.to_string());
        }
        if (is_hidden(target)) {
            return false;
        }
        hides_.push_back({std::move(target), std::move(name)});
        return true;
    }

    // Returns false if the shape was not hidden.
    bool show(const Reference& target) {
        const auto it = std::remove_if(
            hides_.begin(), hides_.end(),
            [&target](const SubmodelHide& item) { return item.target == target; });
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
