#pragma once

#include <optional>
#include <string>
#include <vector>

#include "cmd/command.hpp"
#include "cmd/session.hpp"

namespace ultrasimple::app {

// The logic of an interactive editing session, apart from reading and printing
// lines: the terminal ('edit') and the window both feed it lines and show what
// it returns. It asks before deleting things that others depend on, and warns
// once before 'quit' with unsaved changes.
class EditShell {
public:
    enum class Kind {
        Output,    // what a command printed, or a hint
        Error,     // the command failed; the text has no "error:" prefix
        Question,  // the next line submitted is the answer
    };

    struct Line {
        Kind kind = Kind::Output;
        std::string text;
    };

    struct Result {
        std::vector<Line> lines;
        bool quit = false;              // leave the session
        bool changed = false;           // the model may have changed
        bool awaiting_answer = false;   // a Question is open
        // 'open' was accepted: the text to give to Session::new_window(). Empty
        // otherwise. Only a front end that can show windows acts on it.
        std::string open_window;
    };

    // `session` must outlive the shell.
    explicit EditShell(cmd::Session& session) : session_(session) {}

    // A command line, or the answer to the open question. A blank line does
    // nothing.
    [[nodiscard]] Result submit(const std::string& line);

    // There is no answer to the open question (the input ended): it counts as
    // no.
    [[nodiscard]] Result decline();

    [[nodiscard]] bool awaiting_answer() const noexcept { return pending_.has_value(); }

private:
    cmd::Session& session_;
    bool quit_warned_ = false;
    std::optional<cmd::Command> pending_;  // the delete waiting for a yes
};

}  // namespace ultrasimple::app
