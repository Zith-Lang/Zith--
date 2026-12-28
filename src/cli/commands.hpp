#pragma once
#include "cli/options.hpp"
#include "cli/terminal.hpp"
#include <vector>

namespace zith::cli::commands {

/// stdout/stderr usage printers for a command, built from the parsed options.
struct Printers {
    term::UsagePrinter out;
    term::UsagePrinter err;
};

Printers initPrinters(const Options &opts);

int check(const Options &opts);
int build(const Options &opts);
int execute(const Options &opts);
int run(const Options &opts);
int test(const Options &opts);
int fmt(const Options &opts);
int docs(const Options &opts);
int repl(const Options &opts);
int create(const Options &opts);
int clean(const Options &opts);
int deps(const Options &opts);
int completion(const Options &opts);
int version();
/// Prints the full version banner: version, compiler and LLVM. `info` uses it.
int info();
int help(FILE *dest = stdout);
/// Prints the help for a subcommand named by `context` (e.g. "deps") to
/// `dest`, or the global help when `context` is empty or unknown.
int help(FILE *dest, const std::string &context);
/// Prints the help for a subcommand named by `context` to stdout.
int help(const std::string &context);
/// Prints the `deps` subcommand usage.
int depsHelp(FILE *dest = stdout);

// Shared helpers
std::vector<std::string> collectFiles(const Options &opts);
std::vector<bool> runOnFiles(const Options &opts, const std::vector<std::string> &files,
                             session::Stage stage);
size_t countPassed(const std::vector<bool> &results);

} // namespace zith::cli::commands
