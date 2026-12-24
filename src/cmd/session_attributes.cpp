#include <stdexcept>
#include <string>

#include "cmd/session.hpp"

namespace ultrasimple::cmd {
namespace {

core::Shape* require_shape(core::Document& document, const std::string& name) {
    const core::Uuid id = document.resolve_or_throw(name);
    core::Shape* shape = document.shape(id);
    if (shape == nullptr) {
        throw std::runtime_error("'" + name + "' is not a shape; only the model and its shapes carry attributes");
    }
    return shape;
}

}  // namespace

Outcome Session::run(const AttrCommand& command) {
    return edit([&]() -> std::string {
        if (!command.shape.has_value()) {
            document_->set_attribute(command.key, command.value);
            return "Set model attribute " + command.key;
        }
        core::Shape* shape = require_shape(*document_, *command.shape);
        shape->set_attribute(command.key, command.value);
        return "Set attribute " + command.key + " of " + *command.shape;
    });
}

Outcome Session::run(const UnattrCommand& command) {
    return edit([&]() -> std::string {
        if (!command.shape.has_value()) {
            if (!document_->remove_attribute(command.key)) {
                throw std::runtime_error("the model has no attribute '" + command.key + "'");
            }
            return "Removed model attribute " + command.key;
        }
        core::Shape* shape = require_shape(*document_, *command.shape);
        if (!shape->remove_attribute(command.key)) {
            throw std::runtime_error("'" + *command.shape + "' has no attribute '" +
                                     command.key + "'");
        }
        return "Removed attribute " + command.key + " of " + *command.shape;
    });
}

}  // namespace ultrasimple::cmd
