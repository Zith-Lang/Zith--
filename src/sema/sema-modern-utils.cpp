#include "sema/sema-modern-utils.hpp"

#include "support/int-literal.hpp"

#include <cctype>

namespace zith::sema::modern {

bool looksInteger(std::string_view text) {
    return support::looksIntegerLiteral(text);
}

std::string_view floatSuffix(std::string_view text) {
    // `f`/`F`/`f32` select f32; an unsuffixed literal (or `f64`) is f64. The
    // body must be non-empty so a bare suffix spelling is never treated as a
    // literal.
    constexpr std::string_view kSuffixes[] = {"f32", "f64", "f", "F"};
    for (const auto suffix : kSuffixes) {
        if (text.size() > suffix.size() && text.ends_with(suffix))
            return suffix;
    }
    return {};
}

bool looksFloat(std::string_view text) {
    if (text.empty())
        return false;
    size_t i = 0;
    if (text[0] == '-' || text[0] == '+')
        ++i;
    // A radix prefix makes the token an integer (`0x1e3` is hex, not `1e3`).
    if (i + 1U < text.size() && text[i] == '0') {
        const char prefix = text[i + 1U];
        if (prefix == 'x' || prefix == 'X' || prefix == 'b' || prefix == 'B' || prefix == 'c' ||
            prefix == 'C')
            return false;
    }
    std::string_view body = text.substr(i);
    const auto suffix     = floatSuffix(body);
    if (!suffix.empty())
        body.remove_suffix(suffix.size());
    const bool has_suffix = !suffix.empty();
    bool saw_digit        = false;
    bool saw_dot          = false;
    bool saw_exp          = false;
    for (size_t j = 0; j < body.size(); ++j) {
        const char c = body[j];
        if (c >= '0' && c <= '9') {
            saw_digit = true;
        } else if (c == '.') {
            if (saw_dot || saw_exp)
                return false;
            saw_dot = true;
        } else if (c == 'e' || c == 'E') {
            if (saw_exp || !saw_digit)
                return false;
            saw_exp = true;
            if (j + 1U < body.size() && (body[j + 1U] == '+' || body[j + 1U] == '-'))
                ++j;
            // The exponent needs at least one digit.
            if (j + 1U >= body.size() || body[j + 1U] < '0' || body[j + 1U] > '9')
                return false;
        } else {
            return false;
        }
    }
    // A float literal needs a fractional part or an exponent; otherwise the
    // token is an integer (or malformed). A float suffix is itself enough:
    // `5f` is a valid f32 literal.
    return saw_digit && (saw_dot || saw_exp || has_suffix);
}

bool looksBool(std::string_view text) {
    return text == "true" || text == "false";
}

bool looksString(std::string_view text) {
    return text.size() >= 2 && text.front() == '"' && text.back() == '"';
}

bool looksChar(std::string_view text) {
    return text.size() >= 3 && text.front() == '\'' && text.back() == '\'';
}

[[nodiscard]] CastKind classifyCast(TypeKind from, TypeKind to) {
    const bool from_integer = from == TypeKind::Integer || from == TypeKind::Char;
    const bool to_integer   = to == TypeKind::Integer || to == TypeKind::Char;
    const bool from_enum    = from == TypeKind::Enum;
    if (to == TypeKind::GenericParam && (from_integer || from_enum))
        return CastKind::IntToInt;
    if (from == TypeKind::GenericParam && to_integer)
        return CastKind::IntToInt;
    if (from == TypeKind::GenericParam && to == TypeKind::Float)
        return CastKind::IntToFloat;
    if (from == to && from == TypeKind::Float)
        return CastKind::FloatToFloat;
    if ((from_integer || from_enum) && to_integer)
        return CastKind::IntToInt;
    if ((from_integer || from_enum) && to == TypeKind::Float)
        return CastKind::IntToFloat;
    if (from == TypeKind::Float && to_integer)
        return CastKind::FloatToInt;
    return CastKind::Invalid;
}

SliceSpreadInfo analyzeSliceSpreads(const std::vector<ExpandedCallArgument> &args,
                                    size_t marker_count) {
    SliceSpreadInfo info;
    info.marks.assign(marker_count, false);
    for (const auto &arg : args) {
        if (!arg.isSliceForwarding)
            continue;
        ++info.count;
        info.index = arg.sourceArgument;
        if (arg.sourceArgument < info.marks.size())
            info.marks[arg.sourceArgument] = true;
    }
    return info;
}

bool sliceSpreadIsValid(const SliceSpreadInfo &info, size_t last_written_arg,
                        bool target_is_slice) noexcept {
    return info.count <= 1U &&
           (info.count == 0U || (info.index + 1U == last_written_arg && target_is_slice));
}

std::string_view baseTypeName(std::string_view name) noexcept {
    if (const size_t angle = name.find('<'); angle != std::string_view::npos)
        name = name.substr(0, angle);
    return name;
}

const frontend::Declaration *findDeclarationForResolved(const PerModuleSema &sema,
                                                        const session::ResolvedName &resolved) {
    const session::ModuleKey target_module =
        resolved.target.module.empty() ? sema.module : resolved.target.module;
    PerModuleSema *target =
        sema.owner != nullptr ? sema.owner->findModuleSema(target_module) : nullptr;
    if (target == nullptr)
        return nullptr;
    frontend::DeclId decl_id = resolved.declaration;
    if (!decl_id && resolved.target.localSymbol)
        decl_id = frontend::DeclId{resolved.target.localSymbol.value};
    if (!decl_id || decl_id.value > target->snapshot.declarations().size())
        return nullptr;
    return &target->snapshot.declarations()[decl_id.value - 1U];
}

} // namespace zith::sema::modern
