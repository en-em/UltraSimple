#include "core/document.hpp"

#include <algorithm>
#include <utility>

namespace ultrasimple::core {

Document::Document() {
    const Uuid id = add_coordinate_system("origin");
    default_coordinate_system_id_ = id;
    default_coordinate_system_ = coordinate_system(id)->name();
}

Uuid Document::allocate_id() {
    for (;;) {
        Uuid candidate = Uuid::generate();
        if (entities_.find(candidate) == entities_.end() && !is_tombstoned(candidate)) {
            return candidate;
        }
    }
}

void Document::register_name(const NamedEntity& entity) {
    names_[entity.name()].push_back(entity.id());
}

void Document::unregister_name(const NamedEntity& entity) {
    const auto it = names_.find(entity.name());
    if (it == names_.end()) {
        return;
    }
    auto& ids = it->second;
    ids.erase(std::remove(ids.begin(), ids.end(), entity.id()), ids.end());
    if (ids.empty()) {
        names_.erase(it);
    }
}

void Document::check_name_available(std::string_view name) const {
    if (name.empty()) {
        throw DocumentError(DocumentErrorKind::InvalidArgument, "name must not be empty");
    }
}

Uuid Document::add_parameter(std::string name, std::string expression) {
    check_name_available(name);
    const Uuid id = allocate_id();
    auto parameter = std::make_unique<Parameter>(id, std::move(name), std::move(expression));
    register_name(*parameter);
    parameters_.push_back(id);
    entities_.emplace(id, Entry{std::move(parameter), EntityKind::Parameter});
    return id;
}

Uuid Document::add_coordinate_system(std::string name, std::optional<Uuid> parent) {
    check_name_available(name);
    const Uuid id = allocate_id();
    auto system = std::make_unique<CoordinateSystem>(id, std::move(name), std::move(parent));
    register_name(*system);
    coordinate_systems_.push_back(id);
    entities_.emplace(id, Entry{std::move(system), EntityKind::CoordinateSystem});
    return id;
}

Uuid Document::add_shape(std::string name, PrimitiveType type, const Uuid& coordinate_system) {
    check_name_available(name);
    if (entities_.find(coordinate_system) == entities_.end()) {
        throw DocumentError(DocumentErrorKind::UnknownEntity, "shape coordinate system not found");
    }
    const Uuid id = allocate_id();
    auto shape = std::make_unique<Shape>(id, std::move(name), type, coordinate_system);
    register_name(*shape);
    shapes_.push_back(id);
    entities_.emplace(id, Entry{std::move(shape), EntityKind::Shape});
    return id;
}

Uuid Document::add_submodel(std::string name, std::string path, const Uuid& coordinate_system_id) {
    check_name_available(name);
    if (coordinate_system(coordinate_system_id) == nullptr) {
        throw DocumentError(DocumentErrorKind::UnknownEntity,
                            "submodel coordinate system not found");
    }
    const Uuid id = allocate_id();
    auto instance =
        std::make_unique<Submodel>(id, std::move(name), std::move(path), coordinate_system_id);
    register_name(*instance);
    submodels_.push_back(id);
    entities_.emplace(id, Entry{std::move(instance), EntityKind::Submodel});
    return id;
}

Parameter* Document::parameter(const Uuid& id) {
    return const_cast<Parameter*>(static_cast<const Document&>(*this).parameter(id));
}

const Parameter* Document::parameter(const Uuid& id) const {
    const auto it = entities_.find(id);
    if (it == entities_.end() || it->second.kind != EntityKind::Parameter) {
        return nullptr;
    }
    return static_cast<const Parameter*>(it->second.entity.get());
}

Shape* Document::shape(const Uuid& id) {
    return const_cast<Shape*>(static_cast<const Document&>(*this).shape(id));
}

const Shape* Document::shape(const Uuid& id) const {
    const auto it = entities_.find(id);
    if (it == entities_.end() || it->second.kind != EntityKind::Shape) {
        return nullptr;
    }
    return static_cast<const Shape*>(it->second.entity.get());
}

CoordinateSystem* Document::coordinate_system(const Uuid& id) {
    return const_cast<CoordinateSystem*>(static_cast<const Document&>(*this).coordinate_system(id));
}

const CoordinateSystem* Document::coordinate_system(const Uuid& id) const {
    const auto it = entities_.find(id);
    if (it == entities_.end() || it->second.kind != EntityKind::CoordinateSystem) {
        return nullptr;
    }
    return static_cast<const CoordinateSystem*>(it->second.entity.get());
}

Submodel* Document::submodel(const Uuid& id) {
    return const_cast<Submodel*>(static_cast<const Document&>(*this).submodel(id));
}

const Submodel* Document::submodel(const Uuid& id) const {
    const auto it = entities_.find(id);
    if (it == entities_.end() || it->second.kind != EntityKind::Submodel) {
        return nullptr;
    }
    return static_cast<const Submodel*>(it->second.entity.get());
}

NamedEntity* Document::entity(const Uuid& id) {
    return const_cast<NamedEntity*>(static_cast<const Document&>(*this).entity(id));
}

const NamedEntity* Document::entity(const Uuid& id) const {
    const auto it = entities_.find(id);
    return it == entities_.end() ? nullptr : it->second.entity.get();
}

const Control* Document::find_control(const Uuid& parameter) const {
    const auto it = std::find_if(controls_.begin(), controls_.end(), [&parameter](const Control& item) {
        return item.parameter == parameter;
    });
    return it == controls_.end() ? nullptr : &*it;
}

void Document::set_control(Control control) {
    if (control.min.has_value() && control.max.has_value() && *control.min > *control.max) {
        throw DocumentError(DocumentErrorKind::InvalidArgument, "min is above max");
    }
    if (control.step.has_value() && !(*control.step > 0.0)) {
        throw DocumentError(DocumentErrorKind::InvalidArgument, "step must be above 0");
    }
    for (Control& item : controls_) {
        if (item.parameter == control.parameter) {
            item = std::move(control);
            return;
        }
    }
    controls_.push_back(std::move(control));
}

bool Document::remove_control(const Uuid& parameter) {
    const auto it = std::remove_if(controls_.begin(), controls_.end(), [&parameter](const Control& item) {
        return item.parameter == parameter;
    });
    const bool found = it != controls_.end();
    controls_.erase(it, controls_.end());
    return found;
}

void Document::remove_entity(const Uuid& id) {
    const auto it = entities_.find(id);
    if (it == entities_.end()) {
        throw DocumentError(DocumentErrorKind::UnknownEntity, "entity not found");
    }

    const NamedEntity& entity = *it->second.entity;
    tombstones_.push_back(Tombstone{entity.id(), entity.name(), it->second.kind});
    unregister_name(entity);

    const auto erase_id = [&id](std::vector<Uuid>& ids) {
        ids.erase(std::remove(ids.begin(), ids.end(), id), ids.end());
    };
    erase_id(parameters_);
    erase_id(shapes_);
    erase_id(coordinate_systems_);
    erase_id(submodels_);
    remove_control(id);

    entities_.erase(it);
}

bool Document::is_tombstoned(const Uuid& id) const {
    return std::any_of(tombstones_.begin(), tombstones_.end(),
                       [&id](const Tombstone& stone) { return stone.id == id; });
}

const Tombstone* Document::tombstone(const Uuid& id) const {
    const auto it = std::find_if(tombstones_.begin(), tombstones_.end(),
                                 [&id](const Tombstone& stone) { return stone.id == id; });
    return it == tombstones_.end() ? nullptr : &*it;
}

bool Document::name_is_taken(std::string_view name) const {
    const auto it = names_.find(std::string(name));
    return it != names_.end() && !it->second.empty();
}

void Document::rename_entity(const Uuid& id, std::string name) {
    NamedEntity* target = entity(id);
    if (target == nullptr) {
        throw DocumentError(DocumentErrorKind::UnknownEntity, "entity not found");
    }
    check_name_available(name);
    if (name == target->name()) {
        return;
    }
    unregister_name(*target);
    target->rename(std::move(name));
    register_name(*target);
}

std::vector<Uuid> Document::candidates_for(std::string_view name) const {
    const auto it = names_.find(std::string(name));
    return it == names_.end() ? std::vector<Uuid>{} : it->second;
}

std::optional<Uuid> Document::resolve(std::string_view name) const {
    const auto matches = candidates_for(name);
    if (matches.size() == 1) {
        return matches.front();
    }
    return std::nullopt;
}

Uuid Document::resolve_or_throw(std::string_view name) const {
    const auto matches = candidates_for(name);
    if (matches.size() == 1) {
        return matches.front();
    }
    if (matches.empty()) {
        throw DocumentError(DocumentErrorKind::UnknownName,
                            "unknown name: " + std::string(name));
    }
    throw DocumentError(DocumentErrorKind::AmbiguousName,
                        "ambiguous name: " + std::string(name) +
                            " matches " + std::to_string(matches.size()) + " entities",
                        matches);
}

std::vector<std::string> Document::ambiguous_names() const {
    std::vector<std::string> result;
    for (const auto& [name, ids] : names_) {
        if (ids.size() > 1) {
            result.push_back(name);
        }
    }
    std::sort(result.begin(), result.end());
    return result;
}

}  // namespace ultrasimple::core
