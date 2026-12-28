#include <exception>
#include <string>

#include "cmd/session.hpp"

// The 'open' command (D57, #83). The session only checks the request and reports
// it in Outcome::open_window; a front end that can show windows calls
// new_window() with that text. Opening is not an edit: it changes no model and
// is not undoable.
namespace ultrasimple::cmd {

Outcome Session::run(const OpenCommand& command) {
    try {
        const ModelId target = resolve_window_target(command.what);
        const std::filesystem::path& file = workspace_->file(target);
        const std::string label = file.empty() ? std::string("the model") : file.filename().string();
        Outcome outcome = Outcome::success("Opening " + label + " in a new window");
        outcome.open_window = command.what;
        return outcome;
    } catch (const std::exception& error) {
        return Outcome::failure(error.what());
    }
}

}  // namespace ultrasimple::cmd
