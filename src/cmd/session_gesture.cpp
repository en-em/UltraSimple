#include <cstdint>
#include <optional>
#include <string_view>

#include "cmd/session.hpp"

// Commands run under a gesture (#84): the steps they record are merged into one
// undo step by Workspace::record(). The gesture is active only while the command
// runs, also if it throws.
namespace ultrasimple::cmd {
namespace {

class GestureScope {
public:
    GestureScope(Workspace& workspace, std::uint64_t gesture) : workspace_(workspace) {
        workspace_.set_active_gesture(gesture);
    }
    ~GestureScope() { workspace_.set_active_gesture(std::nullopt); }

    GestureScope(const GestureScope&) = delete;
    GestureScope& operator=(const GestureScope&) = delete;

private:
    Workspace& workspace_;
};

}  // namespace

Outcome Session::execute(const Command& command, std::uint64_t gesture) {
    const GestureScope scope(*workspace_, gesture);
    return execute(command);
}

Outcome Session::execute_line(std::string_view line, std::uint64_t gesture) {
    const GestureScope scope(*workspace_, gesture);
    return execute_line(line);
}

}  // namespace ultrasimple::cmd
