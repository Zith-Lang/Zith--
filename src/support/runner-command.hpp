#pragma once

#include <string>
#include <vector>

namespace zith::support {

/// Splits a runner command string into argv tokens on unquoted whitespace, so a
/// value like `qemu-aarch64-static -L /usr/aarch64-linux-gnu` becomes three
/// arguments. A backslash escapes the next character and single or double
/// quotes group a token, matching the shell quoting most users expect for a
/// command prefix. An unterminated quote or a trailing backslash is tolerated
/// and kept verbatim, so a malformed value still yields a usable argv.
[[nodiscard]] inline std::vector<std::string> splitRunnerPrefix(const std::string &runner) {
    std::vector<std::string> tokens;
    std::string current;
    bool inToken = false;
    char quote   = '\0';
    bool escaped = false;
    for (const char c : runner) {
        if (escaped) {
            current.push_back(c);
            inToken = true;
            escaped = false;
            continue;
        }
        if (c == '\\') {
            escaped = true;
            inToken = true;
            continue;
        }
        if (quote != '\0') {
            if (c == quote)
                quote = '\0';
            else
                current.push_back(c);
            inToken = true;
            continue;
        }
        if (c == '\'' || c == '"') {
            quote   = c;
            inToken = true;
            continue;
        }
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r') {
            if (inToken) {
                tokens.push_back(current);
                current.clear();
                inToken = false;
            }
            continue;
        }
        current.push_back(c);
        inToken = true;
    }
    if (inToken)
        tokens.push_back(current);
    return tokens;
}

/// Builds the argv used to execute a produced binary. When `runner` is set the
/// program path is appended to the runner's tokens (e.g. an emulator
/// invocation); otherwise the program runs directly.
[[nodiscard]] inline std::vector<std::string> buildExecutionArgv(const std::string &runner,
                                                                 const std::string &exePath) {
    std::vector<std::string> arguments = splitRunnerPrefix(runner);
    arguments.push_back(exePath);
    return arguments;
}

} // namespace zith::support
