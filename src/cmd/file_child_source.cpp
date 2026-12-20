#include "cmd/file_child_source.hpp"

#include <exception>
#include <memory>
#include <string>
#include <utility>

#include "cmd/submodel_check.hpp"
#include "cmd/submodel_path.hpp"
#include "io/file_util.hpp"
#include "io/json_format.hpp"
#include "io/snapshot.hpp"

namespace ultrasimple::cmd {

FileChildSource::FileChildSource(std::filesystem::path container_file)
    : container_(std::move(container_file)) {}

core::LoadedChild FileChildSource::load(const core::Submodel& instance) {
    core::LoadedChild result;
    try {
        const std::filesystem::path file =
            resolve_submodel_path(container_.parent_path(), instance.path());
        result.file_label = file.filename().string();

        const std::string problem = submodel_problem(container_, instance.path());
        if (!problem.empty()) {
            result.problem = problem;
            return result;
        }

        io::LoadResult loaded =
            io::build_document(io::parse_json_text(io::read_text_file(file)));
        result.document = std::make_shared<core::Document>(std::move(loaded.document));
        result.source = std::make_shared<FileChildSource>(file);
    } catch (const std::exception& error) {
        result.document.reset();
        result.source.reset();
        result.problem = error.what();
    }
    return result;
}

}  // namespace ultrasimple::cmd
