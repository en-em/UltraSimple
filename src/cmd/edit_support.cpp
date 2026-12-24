#include "cmd/edit_support.hpp"

#include <optional>
#include <utility>

#include "cmd/appearance.hpp"
#include "core/expression_text.hpp"

namespace ultrasimple::cmd {

std::string joined(const std::vector<std::string>& items, const std::string& separator) {
    std::string result;
    for (const std::string& item : items) {
        if (!result.empty()) {
            result += separator;
        }
        result += item;
    }
    return result;
}

std::string stored(const core::Document& document, core::ChildSource* children,
                   const std::string& text) {
    const core::RewriteResult rewritten = core::to_identity_form(document, text, children);
    if (!rewritten.complete()) {
        throw EditError(joined(rewritten.unresolved, "; "));
    }
    return rewritten.text;
}

std::vector<std::string> stored(const core::Document& document, core::ChildSource* children,
                                const Vec3& values) {
    return {stored(document, children, values[0]), stored(document, children, values[1]),
            stored(document, children, values[2])};
}

std::string kind_label(const core::Document& document, const core::Uuid& id) {
    if (document.parameter(id) != nullptr) {
        return "parameter";
    }
    if (document.shape(id) != nullptr) {
        return "shape";
    }
    if (document.submodel(id) != nullptr) {
        return "submodel";
    }
    return "coordinate system";
}

std::string apply_set(core::Document& document, core::ChildSource* children,
                      const std::string& target, const std::variant<std::string, Vec3>& value) {
    const std::string* scalar = std::get_if<std::string>(&value);
    const Vec3* vector = std::get_if<Vec3>(&value);
    const std::size_t dot = target.find('.');

    if (dot == std::string::npos) {
        const core::Uuid id = document.resolve_or_throw(target);
        core::Parameter* parameter = document.parameter(id);
        if (parameter == nullptr) {
            throw EditError("'" + target + "' is a " + kind_label(document, id) +
                            "; set one of its fields with 'set " + target + ".field = ...'");
        }
        if (scalar == nullptr) {
            throw EditError("a parameter takes a single expression, not three values");
        }
        parameter->set_source(stored(document, children, *scalar));
        return "Set " + target;
    }

    const std::string base = target.substr(0, dot);
    const std::string field = target.substr(dot + 1);
    const core::Uuid id = document.resolve_or_throw(base);

    const auto need_scalar = [&]() -> const std::string& {
        if (scalar == nullptr) {
            throw EditError(field + " takes a single value, not three");
        }
        return *scalar;
    };
    const auto need_vector = [&]() -> const Vec3& {
        if (vector == nullptr) {
            throw EditError(field + " takes three values, for example (1, 2, 3)");
        }
        return *vector;
    };

    if (core::Shape* shape = document.shape(id)) {
        static const char* const kDimensionNames[] = {"width", "height", "depth"};
        for (std::size_t i = 0; i < 3; ++i) {
            if (field == kDimensionNames[i]) {
                std::vector<std::string> dimensions = shape->dimensions();
                if (dimensions.size() != 3) {
                    throw EditError("'" + base + "' does not have three dimensions");
                }
                dimensions[i] = stored(document, children, need_scalar());
                shape->set_dimensions(std::move(dimensions));
                return "Set " + target;
            }
        }
        if (field == "size") {
            shape->set_dimensions(stored(document, children, need_vector()));
        } else if (field == "position") {
            shape->set_position(stored(document, children, need_vector()));
        } else if (field == "color") {
            const std::optional<std::string> color = normalize_color(need_scalar());
            if (!color.has_value()) {
                throw EditError("color must look like #rrggbb, for example #ff8800");
            }
            shape->set_color(*color);
        } else if (field == "opacity") {
            const std::optional<double> opacity = parse_opacity(need_scalar());
            if (!opacity.has_value()) {
                throw EditError("opacity must be a number from 0 to 1");
            }
            shape->set_opacity(*opacity);
        } else {
            throw EditError("a box has no field '" + field +
                            "' (width, height, depth, size, position, color, opacity)");
        }
        return "Set " + target;
    }

    if (core::CoordinateSystem* system = document.coordinate_system(id)) {
        if (field == "shift") {
            system->set_shift(stored(document, children, need_vector()));
        } else if (field == "rotate") {
            system->set_rotate(stored(document, children, need_vector()));
        } else {
            throw EditError("a coordinate system has no field '" + field + "' (shift, rotate)");
        }
        return "Set " + target;
    }

    throw EditError("a parameter has no fields; use 'set " + base + " = ...'");
}

}  // namespace ultrasimple::cmd
