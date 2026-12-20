#pragma once

#include <filesystem>

#include "core/child_source.hpp"

namespace ultrasimple::cmd {

// Loads the files behind submodel instances for the evaluator and the name
// conversion. The path of an instance starts from the folder of the file that
// holds it (D50), so `container_file` is that file; the source handed out for a
// child works from the child's own file. A file that cannot be used (missing,
// invalid, does not evaluate, or part of an include loop) comes back with the
// reason, the same one the unresolved-submodel check gives.
class FileChildSource : public core::ChildSource {
public:
    explicit FileChildSource(std::filesystem::path container_file);

    [[nodiscard]] core::LoadedChild load(const core::Submodel& instance) override;

private:
    std::filesystem::path container_;
};

}  // namespace ultrasimple::cmd
