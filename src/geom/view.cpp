#include "geom/view.hpp"

#include "geom/camera.hpp"

namespace ultrasimple::geom {

View default_view(const Bounds& bounds, double aspect) {
    return Camera::fitted(bounds, aspect).view(aspect);
}

}  // namespace ultrasimple::geom
