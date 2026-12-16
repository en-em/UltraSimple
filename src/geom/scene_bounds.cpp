#include "geom/scene_bounds.hpp"

namespace ultrasimple::geom {

Bounds scene_bounds(const Scene& scene) {
    Bounds bounds;
    for (const SceneShape& shape : scene.shapes) {
        for (const Vertex& vertex : shape.mesh.vertices) {
            bounds.include(shape.world.transform_point({static_cast<double>(vertex.position[0]),
                                                        static_cast<double>(vertex.position[1]),
                                                        static_cast<double>(vertex.position[2])}));
        }
    }
    return bounds;
}

}  // namespace ultrasimple::geom
