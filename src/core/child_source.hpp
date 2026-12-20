#pragma once

#include <memory>
#include <string>

#include "core/document.hpp"
#include "core/submodel.hpp"

namespace ultrasimple::core {

class ChildSource;

// What a ChildSource returns for one submodel instance: the loaded model of the
// child, and a source for the child's own submodels (their paths start from the
// child's folder), or the reason the child cannot be used.
struct LoadedChild {
    std::shared_ptr<const Document> document;  // null when the child cannot be used
    std::shared_ptr<ChildSource> source;       // for the child's submodels; may be null
    std::string file_label;                    // the file's name, for messages
    std::string problem;                       // why the child cannot be used

    [[nodiscard]] bool ok() const noexcept { return document != nullptr; }
};

// Gives the evaluator the loaded models of submodel instances (D54). The
// evaluator does no file access itself; the session implements this over
// files, and tests over memory.
class ChildSource {
public:
    virtual ~ChildSource() = default;

    // Loads the model behind `instance`. Never throws; a child that cannot be
    // used comes back with `problem` set.
    [[nodiscard]] virtual LoadedChild load(const Submodel& instance) = 0;
};

}  // namespace ultrasimple::core
