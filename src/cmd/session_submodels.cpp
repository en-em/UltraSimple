#include <algorithm>
#include <filesystem>
#include <optional>
#include <stdexcept>
#include <string>
#include <system_error>
#include <vector>

#include "cmd/session.hpp"
#include "cmd/submodel_path.hpp"
#include "core/evaluator.hpp"
#include "io/file_util.hpp"
#include "io/json_format.hpp"
#include "io/snapshot.hpp"

namespace ultrasimple::cmd {
namespace {

// The deepest chain of submodels that 'sub' follows when looking for a loop.
constexpr std::size_t kMaxDepth = 32;

// A 'sub' command that cannot be carried out; the message is shown to the user.
class SubmodelError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

std::filesystem::path canonical_or_normal(const std::filesystem::path& path) {
    std::error_code error;
    std::filesystem::path result = std::filesystem::weakly_canonical(path, error);
    if (error) {
        return path.lexically_normal();
    }
    return result;
}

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

// Reads a model file as plain data. Throws SubmodelError with the reason.
io::FileData read_model(const std::filesystem::path& file) {
    std::string text;
    try {
        text = io::read_text_file(file);
    } catch (const std::exception&) {
        throw SubmodelError(file.string() + ": file not found or not readable");
    }
    try {
        return io::parse_json_text(text);
    } catch (const std::exception& error) {
        throw SubmodelError(file.string() + ": " + error.what());
    }
}

// Follows the submodels listed in `data` (a model stored in `folder`) and
// throws if one of them leads back to a file already on `stack`. A child that
// cannot be read ends that branch: it is not a loop.
void check_no_loop(const io::FileData& data, const std::filesystem::path& folder,
                   std::vector<std::filesystem::path>& stack, std::vector<std::string>& chain) {
    if (stack.size() > kMaxDepth) {
        throw SubmodelError("submodels are nested more than " + std::to_string(kMaxDepth) +
                            " levels deep");
    }
    for (const io::SubmodelData& entry : data.submodels) {
        const std::filesystem::path child =
            canonical_or_normal(resolve_submodel_path(folder, entry.path));
        chain.push_back(child.filename().string());
        if (std::find(stack.begin(), stack.end(), child) != stack.end()) {
            throw SubmodelError("it would include itself through: " + joined(chain, " -> "));
        }
        std::optional<io::FileData> next;
        try {
            next = read_model(child);
        } catch (const SubmodelError&) {
            next.reset();
        }
        if (next.has_value()) {
            stack.push_back(child);
            check_no_loop(*next, child.parent_path(), stack, chain);
            stack.pop_back();
        }
        chain.pop_back();
    }
}

}  // namespace

Outcome Session::run(const SubCommand& command) {
    return edit([&]() -> std::string {
        if (base_directory_.empty()) {
            throw SubmodelError(
                "this model has no file, so a relative path has no folder to start from");
        }
        if (document_.name_is_taken(command.name)) {
            throw SubmodelError("the name '" + command.name + "' is already used");
        }
        const core::Uuid system =
            command.in.has_value() ? find_coordinate_system(*command.in) : require_current();

        const std::string stored_path =
            normalize_submodel_path(command.path.value_or(command.name + ".usm"));
        const std::filesystem::path file =
            canonical_or_normal(resolve_submodel_path(base_directory_, stored_path));
        const std::filesystem::path container =
            canonical_or_normal(base_directory_ / file_.filename());
        if (file == container) {
            throw SubmodelError("a model cannot include itself");
        }

        const io::FileData child_data = read_model(file);
        try {
            io::LoadResult child = io::build_document(child_data);
            core::ModelEvaluator evaluator(child.document);
            const core::EvaluationReport report = evaluator.evaluate();
            if (!report.ok()) {
                throw SubmodelError(stored_path +
                                    " does not evaluate: " + report.problems.front().message);
            }
        } catch (const SubmodelError&) {
            throw;
        } catch (const std::exception& error) {
            throw SubmodelError(stored_path + ": " + error.what());
        }

        std::vector<std::filesystem::path> stack{container, file};
        std::vector<std::string> chain{container.filename().string(), file.filename().string()};
        check_no_loop(child_data, file.parent_path(), stack, chain);

        document_.add_submodel(command.name, stored_path, system);
        return "Added submodel " + command.name + " (" + stored_path + ")";
    });
}

}  // namespace ultrasimple::cmd
