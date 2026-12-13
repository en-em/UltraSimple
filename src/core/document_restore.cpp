#include <utility>

#include "core/document.hpp"

namespace ultrasimple::core {
namespace {

void require_usable_id(const Document& document, const Uuid& id) {
    if (id.is_nil()) {
        throw DocumentError(DocumentErrorKind::InvalidArgument, "id must not be nil");
    }
    if (document.id_in_use(id)) {
        throw DocumentError(DocumentErrorKind::InvalidArgument,
                            "id " + id.str() + " is already in use");
    }
}

}  // namespace

Document Document::empty() { return Document(EmptyTag{}); }

bool Document::id_in_use(const Uuid& id) const {
    return entities_.find(id) != entities_.end() || is_tombstoned(id);
}

void Document::restore_coordinate_system(Uuid id, std::string name,
                                         std::optional<Uuid> parent) {
    require_usable_id(*this, id);
    check_name_available(name);
    if (parent.has_value() && coordinate_system(*parent) == nullptr) {
        throw DocumentError(DocumentErrorKind::UnknownEntity,
                            "parent coordinate system " + parent->str() + " not found");
    }

    const bool is_root = !parent.has_value();
    auto system = std::make_unique<CoordinateSystem>(id, std::move(name), std::move(parent));
    register_name(*system);
    if (is_root && default_coordinate_system_id_.is_nil()) {
        default_coordinate_system_id_ = id;
        default_coordinate_system_ = system->name();
    }
    coordinate_systems_.push_back(id);
    entities_.emplace(id, Entry{std::move(system), EntityKind::CoordinateSystem});
}

void Document::restore_parameter(Uuid id, std::string name, std::string expression) {
    require_usable_id(*this, id);
    check_name_available(name);
    auto parameter = std::make_unique<Parameter>(id, std::move(name), std::move(expression));
    register_name(*parameter);
    parameters_.push_back(id);
    entities_.emplace(id, Entry{std::move(parameter), EntityKind::Parameter});
}

void Document::restore_shape(Uuid id, std::string name, PrimitiveType type,
                             const Uuid& coordinate_system_id) {
    require_usable_id(*this, id);
    check_name_available(name);
    if (coordinate_system(coordinate_system_id) == nullptr) {
        throw DocumentError(DocumentErrorKind::UnknownEntity,
                            "coordinate system " + coordinate_system_id.str() + " not found");
    }
    auto shape = std::make_unique<Shape>(id, std::move(name), type, coordinate_system_id);
    register_name(*shape);
    shapes_.push_back(id);
    entities_.emplace(id, Entry{std::move(shape), EntityKind::Shape});
}

void Document::restore_submodel(Uuid id, std::string name, std::string path,
                                const Uuid& coordinate_system_id) {
    require_usable_id(*this, id);
    check_name_available(name);
    if (path.empty()) {
        throw DocumentError(DocumentErrorKind::InvalidArgument, "path must not be empty");
    }
    if (coordinate_system(coordinate_system_id) == nullptr) {
        throw DocumentError(DocumentErrorKind::UnknownEntity,
                            "coordinate system " + coordinate_system_id.str() + " not found");
    }
    auto instance =
        std::make_unique<Submodel>(id, std::move(name), std::move(path), coordinate_system_id);
    register_name(*instance);
    submodels_.push_back(id);
    entities_.emplace(id, Entry{std::move(instance), EntityKind::Submodel});
}

void Document::restore_tombstone(Tombstone tombstone) {
    require_usable_id(*this, tombstone.id);
    tombstones_.push_back(std::move(tombstone));
}

}  // namespace ultrasimple::core
