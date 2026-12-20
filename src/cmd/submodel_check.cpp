#include "cmd/submodel_check.hpp"

#include <algorithm>
#include <optional>
#include <stdexcept>
#include <system_error>
#include <utility>

#include "cmd/file_child_source.hpp"
#include "cmd/submodel_path.hpp"
#include "core/evaluator.hpp"
#include "io/file_util.hpp"
#include "io/json_format.hpp"
#include "io/snapshot.hpp"

namespace ultrasimple::cmd {
namespace {

// The deepest chain of submodels that is followed when looking for a loop.
constexpr std::size_t kMaxDepth = 32;

// A child file that cannot be used; the message is the reason.
class ChildProblem : public std::runtime_error {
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

// Reads a model file as plain data. Throws ChildProblem with the reason.
io::FileData read_model(const std::filesystem::path& file) {
    std::error_code error;
    if (!std::filesystem::exists(file, error)) {
        throw ChildProblem("file not found");
    }
    std::string text;
    try {
        text = io::read_text_file(file);
    } catch (const std::exception&) {
        throw ChildProblem("file not readable");
    }
    try {
        return io::parse_json_text(text);
    } catch (const std::exception& problem) {
        throw ChildProblem(std::string("not a valid model file: ") + problem.what());
    }
}

bool on_stack(const std::vector<std::filesystem::path>& stack,
              const std::filesystem::path& file) {
    return std::any_of(stack.begin(), stack.end(), [&file](const std::filesystem::path& entry) {
        return same_file(entry, file);
    });
}

// Follows the submodels listed in `data` (a model stored in `folder`) and
// throws if one of them leads back to a file already on `stack`. `chain` holds
// the file names along the way, for the message.
void check_no_loop(const io::FileData& data, const std::filesystem::path& folder,
                   std::vector<std::filesystem::path>& stack, std::vector<std::string>& chain) {
    if (stack.size() > kMaxDepth) {
        throw ChildProblem("submodels are nested more than " + std::to_string(kMaxDepth) +
                           " levels deep");
    }
    for (const io::SubmodelData& entry : data.submodels) {
        const std::filesystem::path child =
            canonical_or_normal(resolve_submodel_path(folder, entry.path));
        chain.push_back(child.filename().string());
        if (on_stack(stack, child)) {
            throw ChildProblem("it would include itself: " + joined(chain, " -> "));
        }
        std::optional<io::FileData> next;
        try {
            next = read_model(child);
        } catch (const ChildProblem&) {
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

bool same_file(const std::filesystem::path& a, const std::filesystem::path& b) {
    std::error_code error;
    if (std::filesystem::equivalent(a, b, error) && !error) {
        return true;
    }
    return canonical_or_normal(a) == canonical_or_normal(b);
}

std::string submodel_problem(const std::filesystem::path& container,
                             const std::string& stored_path) {
    try {
        const std::filesystem::path self = canonical_or_normal(container);
        const std::filesystem::path file =
            canonical_or_normal(resolve_submodel_path(container.parent_path(), stored_path));
        if (same_file(file, self)) {
            throw ChildProblem("a model cannot include itself");
        }

        const io::FileData data = read_model(file);

        // The loop check comes first: evaluating the child may load its own
        // submodels, which would not end if the files include each other.
        std::vector<std::filesystem::path> stack{self, file};
        std::vector<std::string> chain{self.filename().string(), file.filename().string()};
        check_no_loop(data, file.parent_path(), stack, chain);

        try {
            io::LoadResult child = io::build_document(data);
            FileChildSource children(file);
            core::ModelEvaluator evaluator(child.document, &children);
            const core::EvaluationReport report = evaluator.evaluate();
            if (!report.ok()) {
                throw ChildProblem("does not evaluate: " + report.problems.front().message);
            }
        } catch (const ChildProblem&) {
            throw;
        } catch (const std::exception& problem) {
            throw ChildProblem(std::string("not a valid model file: ") + problem.what());
        }
        return {};
    } catch (const ChildProblem& problem) {
        return problem.what();
    }
}

std::vector<UnresolvedSubmodel> find_unresolved(const core::Document& document,
                                                const std::filesystem::path& container) {
    std::vector<UnresolvedSubmodel> result;
    for (const core::Uuid& id : document.submodel_ids()) {
        const core::Submodel* instance = document.submodel(id);
        std::string reason = submodel_problem(container, instance->path());
        if (!reason.empty()) {
            result.push_back({id, instance->name(), instance->path(), std::move(reason)});
        }
    }
    return result;
}

}  // namespace ultrasimple::cmd
