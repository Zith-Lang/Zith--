#include "cli/commands.hpp"
#include "cli/terminal.hpp"

#include <cstdio>
#include <cstring>

#if !defined(__clang__)
#define STRINGIFY_IMPL(x) #x
#define STRINGIFY(x) STRINGIFY_IMPL(x)
#endif

namespace zith::cli::commands {

int version() {
    std::printf("%s\n", ZITH_VERSION);
    return 0;
}

int info() {
    auto term = term::init();
    term::UsagePrinter p{stdout, term.coutOn};

    p.bold("Zith ");
    std::printf("- A minimal system programming language\n"
                "Version:  %s\n"
                "Compiler: %s\n",
                ZITH_VERSION,
#if defined(__clang__)
                __clang_version__
#elif defined(__GNUC__) || defined(__GNUG__)
                "GCC " STRINGIFY(__GNUC__) "." STRINGIFY(__GNUC_MINOR__) "." STRINGIFY(
                    __GNUC_PATCHLEVEL__)
#elif defined(_MSC_FULL_VER)
                "MSVC " STRINGIFY(_MSC_FULL_VER)
#else
                "unknown compiler"
#endif
    );
#ifdef ZITH_LLVM_VERSION
    std::printf("LLVM:     %s (enabled)\n", ZITH_LLVM_VERSION);
#else
    std::printf("LLVM:     disabled\n");
#endif
    return 0;
}

int help(const std::string &context) {
    return help(stdout, context);
}

int help(FILE *dest, const std::string &context) {
    if (context == "deps")
        return depsHelp(dest);
    return help(dest);
}

int help(FILE *dest) {
    auto term = term::init();
    term::UsagePrinter p{dest, term.coutOn};

    p.bold("Zith ");
    std::fprintf(dest, "- A minimal system programming language\n\n");
    p.section("USAGE:");
    std::fprintf(dest, "    zithc [OPTIONS] <COMMAND> [ARGS]\n\n");
    p.section("COMMANDS:");
    p.green("  build [FILE|DIR]");
    std::fprintf(dest, "   Build project files (uses ZithProject.toml)\n");
    p.green("  run [FILE|DIR]");
    std::fprintf(dest, "     Build and execute\n");
    p.green("  execute [FILE|DIR]");
    std::fprintf(dest, " Compile and execute a source file\n");
    p.green("  check [FILE|DIR]");
    std::fprintf(dest, "   Type-check files (uses ZithProject.toml)\n");
    p.green("  fmt [DIR|FILE]");
    std::fprintf(dest, "      Format source files\n");
    p.green("  create <NAME>");
    std::fprintf(dest, "      Create a new project\n");
    p.green("  deps <SUB>");
    std::fprintf(dest, "          Manage dependencies (list|add|remove|resolve)\n");
    p.green("  test");
    std::fprintf(dest, "             Run tests\n");
    p.green("  docs");
    std::fprintf(dest, "             Generate documentation\n");
    p.green("  repl");
    std::fprintf(dest, "             Start interactive REPL [soon, not implemented]\n");
    p.green("  clean");
    std::fprintf(dest, "            Clean build artifacts\n");
    p.green("  completion <SHELL>");
    std::fprintf(dest, " Generate shell completion scripts (bash|zsh|fish)\n");
    p.green("  info");
    std::fprintf(dest, "             Show compiler version information\n");
    p.green("  -h, --help");
    std::fprintf(dest, "   Show this help message\n");
    p.green("      --version");
    std::fprintf(dest, " Show version information\n\n");
    p.section("OPTIONS:");
    p.flag("-h, --help", "Show help");
    p.flag("    --version", "Show version");
    p.flag("-m, --mode <debug|dev|release|fast|small>", "Build mode [default: debug]");
    p.flag("-o, --output <FILE>", "Output file path");
    p.flag("-I, --include <DIR>", "Add include directory (repeatable)");
    p.flag("    --c-source-dir <DIR>", "Add a root for recursive .c discovery (repeatable)");
    p.flag("-L <DIR>", "Add library search directory (repeatable)");
    p.flag("-l <NAME>", "Link library by validated name (repeatable)");
    p.flag("-D <NAME[=VALUE]>", "Define a C preprocessor value for header imports");
    p.flag("-A, --assets <DIR>", "Add asset directory (repeatable)");
    p.flag("    --check", "Check formatting without modifying");
    p.flag("-i, --in-place", "Format files in-place");
    p.flag("    --emit <ast|hir|ir|asm|obj|bin>", "Emit intermediate representation");
    p.flag("    --target <TRIPLE>", "Target triple for cross-compilation");
    p.flag("    --sysroot <DIR>", "Sysroot for cross-compilation linking");
    p.flag("    --runner <CMD>", "Prefix to run the produced binary (e.g. 'qemu-aarch64 -L "
                                 "<sysroot>'); ZITH_RUNNER is the fallback");
    p.flag("    --c-driver <PATH>",
           "C/link compiler override for cross builds; ZITH_CC is the fallback");
    p.flag("    --no-system-includes", "Do not resolve imports from system C header dirs");
    p.flag("    --no-cache", "Do not read or write the persistent .zith-cache");
    p.flag("    --filter <SUBSTRING>", "Run test names containing module::function substring");
    p.flag("    --emit-tokens", "Print and emit tokens");
    p.flag("    --emit-cst", "Print and emit the concrete syntax tree");
    p.flag("    --emit-ast", "Emit AST");
    p.flag("    --emit-hir", "Emit HIR");
    p.flag("    --emit-vir", "Emit VM v2 IR (not LLVM IR)");
    p.flag("    --emit-ir", "Emit LLVM IR");
    p.flag("    --emit-asm", "Emit assembly");
    p.flag("    --emit-all", "Emit tokens, CST, AST, HIR, VIR, IR, and assembly");
    p.flag("    --interpreted", "Execute through the HIR interpreter");
    p.flag("    --virtual-machine", "Execute through the portable VM v2 (no native codegen)");
    p.flag("    --sandbox", "Run in the VM Sandbox with bounded instructions, output, and time");
    p.flag("    --sandbox-max-instructions <n>", "Set the VM Sandbox instruction budget");
    p.flag("    --sandbox-max-output <bytes>", "Set the VM Sandbox captured-output limit");
    p.flag("    --sandbox-timeout-ms <n>", "Set the VM Sandbox wall-clock timeout");
    p.flag("    --opt-level <0-3>", "Optimization level");
    p.flag("    --debug-level <0-3>", "Debug info level");
    p.flag("-s, --strict", "Apply stricter rules");
    p.flag("    --lto", "Enable LTO");
    p.flag("    --strip-debug", "Strip debug symbols");
    p.flag("-c, --color <auto|on|off>", "Color output [default: auto]");
    p.flag("-v, --verbose", "Verbose output, including test runner progress");
    p.flag("    --debug-sema", "Print semantic analysis probes");
    p.flag("-y, --yes", "Assume yes for destructive confirmations (e.g. 'clean')");
    p.section("DOCS OPTIONS (for 'zithc docs'):");
    p.flag("    --interface", "Document the public interface [default]");
    p.flag("    --spec", "Document all project symbols");
    p.flag("    --mode=interface|spec", "Select the docs mode");
    p.flag("    --out[=PATH]", "Write API.md under docs/, or under PATH relative to the project root");
    p.flag("    --index", "Write a multipage README and module pages (requires --out)");
    p.flag("    --error", "Include partial documentation and an Errors section on failure");
    p.flag("    --force", "Replace generated files that already exist");
    std::fprintf(dest, "\n");
    p.section("EXAMPLES:");
    std::fprintf(dest, "    zithc build\n"
                       "    zithc run main.zithm -m release\n"
                       "    zithc run main.zithm         # build + execute\n"
                       "    zithc execute main.zithm     # compile and execute a source file\n"
                       "    zithc docs --spec --out\n"
                       "    zithc docs --index --out=docs/api\n");
    return 0;
}

int depsHelp(FILE *dest) {
    auto term = term::init();
    term::UsagePrinter p{dest, term.coutOn};

    p.bold("Zith ");
    std::fprintf(dest, "- dependency management\n\n");
    p.section("USAGE:");
    std::fprintf(dest, "    zithc deps <SUBCOMMAND> [ARGS]\n\n");
    p.section("SUBCOMMANDS:");
    const auto entry = [&](const char *usage, const char *desc) {
        p.green("  ");
        p.green(usage);
        const auto pad = 30 - static_cast<int>(std::strlen(usage)) - 2;
        std::fprintf(dest, "%*s%s\n", pad < 1 ? 1 : pad, "", desc);
    };
    entry("list", "List declared dependencies");
    entry("add <name> <path>", "Add a local path dependency to ZithProject.toml");
    entry("remove <name>", "Remove a dependency declaration");
    entry("resolve", "Resolve the local graph and write Zith.lock");
    std::fprintf(dest, "\n");
    p.section("PLANNED (not implemented yet):");
    entry("publish, unpublish, update", "Reserved for a later release");
    std::fprintf(dest, "\n");
    p.section("NOTES:");
    std::fprintf(dest, "    add and remove change only ZithProject.toml.\n"
                       "    Run 'zithc deps resolve' to refresh Zith.lock before check/build/run.\n");
    return 0;
}

} // namespace zith::cli::commands
