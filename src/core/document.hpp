#pragma once

#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "core/coordinate_system.hpp"
#include "core/document_error.hpp"
#include "core/entity.hpp"
#include "core/parameter.hpp"
#include "core/shape.hpp"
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

    // --- Entity creation ---
    Uuid add_parameter(std::string name, std::string expression);
    Uuid add_coordinate_system(std::string name, std::optional<Uuid> parent = std::nullopt);
    Uuid add_shape(std::string name, PrimitiveType type, const Uuid& coordinate_system);

    // --- Entity access ---
    [[nodiscard]] Parameter* parameter(const Uuid& id);
    [[nodiscard]] const Parameter* parameter(const Uuid& id) const;
    [[nodiscard]] Shape* shape(const Uuid& id);
    [[nodiscard]] const Shape* shape(const Uuid& id) const;
    [[nodiscard]] CoordinateSystem* coordinate_system(const Uuid& id);
    [[nodiscard]] const CoordinateSystem* coordinate_system(const Uuid& id) const;
    [[nodiscard]] NamedEntity* entity(const Uuid& id);
    [[nodiscard]] const NamedEntity* entity(const Uuid& id) const;

    [[nodiscard]] std::size_t parameter_count() const noexcept { return parameters_.size(); }
    [[nodiscard]] std::size_t shape_count() const noexcept { return shapes_.size(); }
    [[nodiscard]] std::size_t coordinate_system_count() const noexcept {
        return coordinate_systems_.size();
    }

    // Entities in creation order; used by the evaluator.
    [[nodiscard]] const std::vector<Uuid>& parameter_ids() const noexcept { return parameters_; }
    [[nodiscard]] const std::vector<Uuid>& shape_ids() const noexcept { return shapes_; }
    [[nodiscard]] const std::vector<Uuid>& coordinate_system_ids() const noexcept {
        return coordinate_systems_;
    }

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

    // --- Resolution of qualified names (shape.dimension) ---
    [[nodiscard]] std::optional<std::string> resolve_qualified(std::string_view qualified) const;

    [[nodiscard]] const std::string& default_coordinate_system() const noexcept {
        return default_coordinate_system_;
    }

private:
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
    std::vector<Tombstone> tombstones_;
    std::string default_coordinate_system_;
    Uuid default_coordinate_system_id_;
};

}  // namespace ultrasimple::core
