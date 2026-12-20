#include "geom/scene.hpp"

#include <algorithm>
#include <exception>
#include <filesystem>
#include <memory>
#include <system_error>
#include <utility>
#include <vector>

#include "core/child_source.hpp"
#include "geom/transform.hpp"
#include "io/file_util.hpp"
#include "io/json_format.hpp"
#include "io/snapshot.hpp"

namespace ultrasimple::geom {
namespace {

namespace fs = std::filesystem;

// How many files may be nested inside each other.
constexpr std::size_t kMaxNesting = 32;

const char* type_name(core::PrimitiveType type) {
    switch (type) {
        case core::PrimitiveType::Box: return "box";
        case core::PrimitiveType::Pyramid: return "pyramid";
        case core::PrimitiveType::TruncatedPyramid: return "truncated pyramid";
        case core::PrimitiveType::Cone: return "cone";
        case core::PrimitiveType::TruncatedCone: return "truncated cone";
        case core::PrimitiveType::Sphere: return "sphere";
    }
    return "shape";
}

int hex_value(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

// Adds the drawable shapes of one model. `base` places the model in the world
// and `prefix` is the instance path that leads to it ("" or "leg2/").
void add_shapes(const core::Document& document, const core::ModelEvaluator& evaluator,
                const Mat4& base, const std::string& prefix, SceneResult& result) {
    for (const core::Uuid& id : document.shape_ids()) {
        ++result.scene.shape_total;

        const core::Shape* shape = document.shape(id);
        const std::string path = prefix + shape->name();
        const std::string label = "shape '" + path + "'";

        if (shape->type() != core::PrimitiveType::Box) {
            result.warnings.push_back(label + ": " + type_name(shape->type()) +
                                      " has no mesh yet and is not drawn");
            continue;
        }

        double dimensions[3];
        bool evaluated = true;
        for (std::size_t i = 0; i < 3; ++i) {
            const auto value = evaluator.dimension_value(id, i);
            if (!value.has_value()) {
                evaluated = false;
                break;
            }
            dimensions[i] = *value;
        }
        if (!evaluated) {
            result.warnings.push_back(label + ": no evaluated dimensions, is not drawn");
            continue;
        }
        if (dimensions[0] < 0.0 || dimensions[1] < 0.0 || dimensions[2] < 0.0) {
            result.warnings.push_back(label + ": a dimension is negative, is not drawn");
            continue;
        }

        const MatrixResult placement = shape_matrix(document, evaluator, id);
        if (!placement.matrix.has_value()) {
            result.warnings.push_back(label + ": " + placement.error + ", is not drawn");
            continue;
        }

        SceneShape drawn;
        drawn.id = id;
        drawn.name = shape->name();
        drawn.path = path;
        drawn.type = shape->type();
        drawn.mesh = make_box(dimensions[0], dimensions[1], dimensions[2]);
        drawn.world = base * *placement.matrix;

        if (const auto color = parse_color(shape->color())) {
            drawn.color = *color;
        } else {
            result.warnings.push_back(label + ": colour '" + shape->color() +
                                      "' is not #rrggbb, using the default");
        }

        const double opacity = shape->opacity();
        drawn.opacity = std::clamp(opacity, 0.0, 1.0);
        if (opacity != drawn.opacity) {
            result.warnings.push_back(label + ": opacity is outside 0 to 1, clamped");
        }

        result.scene.shapes.push_back(std::move(drawn));
    }
}

bool same_file(const fs::path& a, const fs::path& b) {
    std::error_code error;
    if (fs::equivalent(a, b, error) && !error) {
        return true;
    }
    return a.lexically_normal() == b.lexically_normal();
}

bool is_being_included(const std::vector<fs::path>& chain, const fs::path& file) {
    return std::any_of(chain.begin(), chain.end(),
                       [&file](const fs::path& included) { return same_file(included, file); });
}

// Adds the shapes of the submodel instances of one model, and of the instances
// inside them. `chain` holds the files being included, outermost first, the
// file of `document` last. `children` loads the submodel files of `document`.
void add_submodels(const core::Document& document, const core::ModelEvaluator& evaluator,
                   const fs::path& container_file, const Mat4& base, const std::string& prefix,
                   core::ChildSource* children, std::vector<fs::path>& chain,
                   SceneResult& result) {
    for (const core::Uuid& id : document.submodel_ids()) {
        const core::Submodel* submodel = document.submodel(id);
        const std::string instance = prefix + submodel->name();
        const auto skip = [&](const std::string& reason) {
            result.warnings.push_back("submodel '" + instance + "' (" + submodel->path() +
                                      "): " + reason + ", nothing is drawn");
        };

        if (chain.size() > kMaxNesting) {
            skip("submodels are nested more than 32 levels deep");
            continue;
        }

        const fs::path file = container_file.parent_path() / fs::path(submodel->path());
        if (is_being_included(chain, file)) {
            skip("the file includes itself, directly or through other submodels");
            continue;
        }

        const MatrixResult placement =
            world_matrix(document, evaluator, submodel->coordinate_system());
        if (!placement.matrix.has_value()) {
            skip(placement.error);
            continue;
        }

        std::optional<io::LoadResult> loaded;
        try {
            loaded.emplace(io::build_document(io::parse_json_text(io::read_text_file(file))));
        } catch (const std::exception& error) {
            skip(std::string("cannot load the file: ") + error.what());
            continue;
        }
        for (const std::string& warning : loaded->warnings) {
            result.warnings.push_back("submodel '" + instance + "': " + warning);
        }

        // The child's own expressions may read from its submodels, so its
        // evaluator needs the source of the child's files, and so do the
        // instances inside it.
        std::shared_ptr<core::ChildSource> child_source;
        if (children != nullptr) {
            child_source = children->load(*submodel).source;
        }

        core::ModelEvaluator child_evaluator(loaded->document, child_source.get());
        const core::EvaluationReport report = child_evaluator.evaluate();
        if (!report.ok()) {
            skip("the file does not evaluate: " + report.problems.front().message);
            continue;
        }

        const Mat4 child_base = base * *placement.matrix;
        add_shapes(loaded->document, child_evaluator, child_base, instance + "/", result);

        chain.push_back(file);
        add_submodels(loaded->document, child_evaluator, file, child_base, instance + "/",
                      child_source.get(), chain, result);
        chain.pop_back();
    }
}

}  // namespace

std::optional<std::array<float, 3>> parse_color(std::string_view text) {
    if (text.size() != 7 || text.front() != '#') {
        return std::nullopt;
    }
    std::array<float, 3> color{};
    for (std::size_t channel = 0; channel < 3; ++channel) {
        const int high = hex_value(text[1 + channel * 2]);
        const int low = hex_value(text[2 + channel * 2]);
        if (high < 0 || low < 0) {
            return std::nullopt;
        }
        color[channel] = static_cast<float>(high * 16 + low) / 255.0f;
    }
    return color;
}

SceneResult build_scene(const core::Document& document, const core::ModelEvaluator& evaluator) {
    SceneResult result;
    add_shapes(document, evaluator, Mat4::identity(), "", result);
    return result;
}

SceneResult build_scene(const core::Document& document, const core::ModelEvaluator& evaluator,
                        const std::filesystem::path& container_file,
                        core::ChildSource* children) {
    SceneResult result;
    add_shapes(document, evaluator, Mat4::identity(), "", result);

    std::vector<fs::path> chain{container_file};
    add_submodels(document, evaluator, container_file, Mat4::identity(), "", children, chain,
                  result);
    return result;
}

}  // namespace ultrasimple::geom
