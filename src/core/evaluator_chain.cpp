#include <string>

#include "core/evaluator.hpp"

// The placement numbers of a submodel instance, read by the chain of instances
// that leads to it. The keys are the ones evaluator.cpp builds: the prefix of
// the chain ("i:<instance>/" for each instance, outermost first), then "t:"
// (shift), "r:" (rotate) or "s:" (position of a shape), the id and the axis.
// tests/geom_override_scene_tests.cpp checks that the empty chain gives what the
// accessors without a chain give, which catches a change in either place.
namespace ultrasimple::core {
namespace {

std::string key_of(const InstanceChain& chain, char kind, const Uuid& id, std::size_t axis) {
    std::string key;
    for (const Uuid& instance : chain) {
        key += "i:" + instance.str() + "/";
    }
    key += std::string(1, kind) + ":" + id.str() + ":" + std::to_string(axis);
    return key;
}

}  // namespace

std::optional<double> ModelEvaluator::shift_value(const InstanceChain& chain,
                                                  const Uuid& coordinate_system,
                                                  std::size_t axis) const {
    const auto it = values_.find(key_of(chain, 't', coordinate_system, axis));
    return it == values_.end() ? std::nullopt : std::optional<double>{it->second};
}

std::optional<double> ModelEvaluator::rotate_value(const InstanceChain& chain,
                                                   const Uuid& coordinate_system,
                                                   std::size_t axis) const {
    const auto it = values_.find(key_of(chain, 'r', coordinate_system, axis));
    return it == values_.end() ? std::nullopt : std::optional<double>{it->second};
}

std::optional<double> ModelEvaluator::position_value(const InstanceChain& chain,
                                                     const Uuid& shape, std::size_t axis) const {
    const auto it = values_.find(key_of(chain, 's', shape, axis));
    return it == values_.end() ? std::nullopt : std::optional<double>{it->second};
}

}  // namespace ultrasimple::core
