#pragma once

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "core/control.hpp"
#include "core/coordinate_system.hpp"
#include "core/document_error.hpp"
#include "core/entity.hpp"
#include "core/parameter.hpp"
#include "core/shape.hpp"
#include "core/submodel.hpp"
#include "core/uuid.hpp"

namespace ultrasimple::core {

struct Tombstone {
    Uuid id;
    std::string name;
    EntityKind kind;
};

class Document {
public:
    Document();

    // A document with no entities at all, not even the default coordinate
    // system. Used when loading a file; new models use Document().
    [[nodiscard]] static Document empty();

    // --- Entity creation ---
    Uuid add_parameter(std::string name, std::string expression);
    Uuid add_coordinate_system(std::string name, std::optional<Uuid> parent = std::nullopt);
    Uuid add_shape(std::string name, PrimitiveType type, const Uuid& coordinate_system);
    Uuid add_submodel(std::string name, std::string path, const Uuid& coordinate_system_id);

    // --- Entity access ---
    [[nodiscard]] Parameter* parameter(const Uuid& id);
    [[nodiscard]] const Parameter* parameter(const Uuid& id) const;
    [[nodiscard]] Shape* shape(const Uuid& id);
    [[nodiscard]] const Shape* shape(const Uuid& id) const;
    [[nodiscard]] CoordinateSystem* coordinate_system(const Uuid& id);
    [[nodiscard]] const CoordinateSystem* coordinate_system(const Uuid& id) const;
    [[nodiscard]] Submodel* submodel(const Uuid& id);
    [[nodiscard]] const Submodel* submodel(const Uuid& id) const;
    [[nodiscard]] NamedEntity* entity(const Uuid& id);
    [[nodiscard]] const NamedEntity* entity(const Uuid& id) const;

    [[nodiscard]] std::size_t parameter_count() const noexcept { return parameters_.size(); }
    [[nodiscard]] std::size_t shape_count() const noexcept { return shapes_.size(); }
    [[nodiscard]] std::size_t coordinate_system_count() const noexcept {
        return coordinate_systems_.size();
    }
    [[nodiscard]] std::size_t submodel_count() const noexcept { return submodels_.size(); }

    // Entities in creation order; used by the evaluator.
    [[nodiscard]] const std::vector<Uuid>& parameter_ids() const noexcept { return parameters_; }
    [[nodiscard]] const std::vector<Uuid>& shape_ids() const noexcept { return shapes_; }
    [[nodiscard]] const std::vector<Uuid>& coordinate_system_ids() const noexcept {
        return coordinate_systems_;
    }
    [[nodiscard]] const std::vector<Uuid>& submodel_ids() const noexcept { return submodels_; }

    // --- Attributes of the model itself ---
    // Free-form name and text value pairs, sorted by name. They are stored and
    // edited but never interpreted or evaluated. Shapes carry their own.
    [[nodiscard]] const std::map<std::string, std::string>& attributes() const noexcept {
        return attributes_;
    }

    void set_attribute(std::string key, std::string value) {
        attributes_.insert_or_assign(std::move(key), std::move(value));
    }

    // Returns false if there was no attribute with that name.
    bool remove_attribute(const std::string& key) { return attributes_.erase(key) > 0; }

    // --- Pinned parameters (controls), in the order they were pinned ---
    // Keyed by the id of the parameter. An entry whose parameter does not exist
    // (a file edited by hand) is kept; removing a parameter with remove_entity()
    // removes its entry.
    [[nodiscard]] const std::vector<Control>& controls() const noexcept { return controls_; }
    [[nodiscard]] const Control* find_control(const Uuid& parameter) const;

    // Adds the entry, or replaces the one for the same parameter in place, which
    // keeps its place in the order. Throws DocumentError (InvalidArgument) if min
    // is above max or step is not above 0. Does not check that the parameter
    // exists.
    void set_control(Control control);

    // Returns false if the parameter was not pinned.
    bool remove_control(const Uuid& parameter);

    // --- Restoring saved entities (the caller supplies the identity) ---
    // These throw DocumentError if the id is nil, already in use, or
    // tombstoned, or if a referenced entity does not exist.
    void restore_coordinate_system(Uuid id, std::string name, std::optional<Uuid> parent);
    void restore_parameter(Uuid id, std::string name, std::string expression);
    void restore_shape(Uuid id, std::string name, PrimitiveType type,
                       const Uuid& coordinate_system);
    void restore_submodel(Uuid id, std::string name, std::string path,
                          const Uuid& coordinate_system_id);
    void restore_tombstone(Tombstone tombstone);
    [[nodiscard]] bool id_in_use(const Uuid& id) const;

    // --- Removal and tombstones ---
    void remove_entity(const Uuid& id);
    [[nodiscard]] bool is_tombstoned(const Uuid& id) const;
    [[nodiscard]] const std::vector<Tombstone>& tombstones() const noexcept {
        return tombstones_;
    }
    [[nodiscard]] const Tombstone* tombstone(const Uuid& id) const;

    // --- Name resolution ---
    [[nodiscard]] bool name_is_taken(std::string_view name) const;
    void rename_entity(const Uuid& id, std::string name);
    [[nodiscard]] std::optional<Uuid> resolve(std::string_view name) const;
    [[nodiscard]] Uuid resolve_or_throw(std::string_view name) const;
    [[nodiscard]] std::vector<Uuid> candidates_for(std::string_view name) const;
    [[nodiscard]] std::vector<std::string> ambiguous_names() const;

    [[nodiscard]] const std::string& default_coordinate_system() const noexcept {
        return default_coordinate_system_;
    }

private:
    struct EmptyTag {};
    explicit Document(EmptyTag) {}

    struct Entry {
        std::unique_ptr<NamedEntity> entity;
        EntityKind kind;
    };

    Uuid allocate_id();
    void register_name(const NamedEntity& entity);
    void unregister_name(const NamedEntity& entity);
    void check_name_available(std::string_view name) const;

    std::unordered_map<Uuid, Entry, UuidHash> entities_;
    std::unordered_map<std::string, std::vector<Uuid>> names_;
    std::vector<Uuid> parameters_;
    std::vector<Uuid> shapes_;
    std::vector<Uuid> coordinate_systems_;
    std::vector<Uuid> submodels_;
    std::vector<Tombstone> tombstones_;
    std::map<std::string, std::string> attributes_;
    std::vector<Control> controls_;
    std::string default_coordinate_system_;
    Uuid default_coordinate_system_id_;
};

}  // namespace ultrasimple::core
