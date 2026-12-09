#pragma once

#include <map>
#include <string>
#include <utility>
#include <vector>

#include "core/entity.hpp"

namespace ultrasimple::core {

enum class PrimitiveType {
    Box,
    Pyramid,
    TruncatedPyramid,
    Cone,
    TruncatedCone,
    Sphere,
    // Deprecated alias of Box, kept only so that existing tests still compile.
    // Remove it once they use Box.
    Cuboid = Box,
};

class Shape : public NamedEntity {
public:
    Shape(Uuid id, std::string name, PrimitiveType type, Uuid coordinate_system)
        : NamedEntity(std::move(id), std::move(name)),
          type_(type),
          coordinate_system_(std::move(coordinate_system)) {}

    [[nodiscard]] EntityKind kind() const noexcept override { return EntityKind::Shape; }

    [[nodiscard]] PrimitiveType type() const noexcept { return type_; }

    [[nodiscard]] const Uuid& coordinate_system() const noexcept { return coordinate_system_; }

    void set_coordinate_system(Uuid coordinate_system) {
        coordinate_system_ = std::move(coordinate_system);
    }

    [[nodiscard]] const std::vector<std::string>& dimensions() const noexcept {
        return dimensions_;
    }

    void set_dimensions(std::vector<std::string> dimensions) {
        dimensions_ = std::move(dimensions);
    }

    [[nodiscard]] const std::vector<std::string>& position() const noexcept { return position_; }

    void set_position(std::vector<std::string> position) { position_ = std::move(position); }

    [[nodiscard]] std::string color() const { return color_; }

    void set_color(std::string color) { color_ = std::move(color); }

    [[nodiscard]] double opacity() const noexcept { return opacity_; }

    void set_opacity(double opacity) { opacity_ = opacity; }

    // User-defined attributes: free-form name and text value pairs, sorted by name.
    // They are stored and edited but never interpreted or evaluated.
    [[nodiscard]] const std::map<std::string, std::string>& attributes() const noexcept {
        return attributes_;
    }

    void set_attribute(std::string key, std::string value) {
        attributes_.insert_or_assign(std::move(key), std::move(value));
    }

    // Returns false if there was no attribute with that name.
    bool remove_attribute(const std::string& key) { return attributes_.erase(key) > 0; }

    [[nodiscard]] std::size_t dimension_count() const noexcept;

private:
    PrimitiveType type_;
    Uuid coordinate_system_;
    std::vector<std::string> dimensions_;
    std::vector<std::string> position_{"0", "0", "0"};
    std::string color_{"#cccccc"};
    double opacity_{1.0};
    std::map<std::string, std::string> attributes_;
};

[[nodiscard]] std::size_t expected_dimension_count(PrimitiveType type) noexcept;

}  // namespace ultrasimple::core
