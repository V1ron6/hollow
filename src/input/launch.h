#pragma once
#include <string>

namespace hollow::input {

// Open a program, file, folder or URL like double-clicking it (ShellExecute "open").
// args is passed as the command line. Returns false if Windows refused.
bool launch(const std::string& target, const std::string& args);

}  // namespace hollow::input
