#pragma once

#include <iosfwd>
#include <string>

#include "cmd/session.hpp"

namespace ultrasimple::app {

// Executes `script` line by line against `session`. Stops at the first failing
// command, reporting "<script_name>:<line>: error: ..." on `err`, and returns
// kExitScript. A 'quit' ends the script early. Nothing is saved unless the
// script says 'save'. Returns kExitOk if every command succeeded.
int run_script(cmd::Session& session, std::istream& script, const std::string& script_name,
               std::ostream& out, std::ostream& err);

// Interactive loop: prompts on `out`, reads commands from `in`, reports errors
// on `err`. Asks before deleting things that depend on the deleted item, and
// warns once before quitting with unsaved changes. End of input quits.
int run_edit(cmd::Session& session, std::istream& in, std::ostream& out, std::ostream& err);

}  // namespace ultrasimple::app
