#pragma once

#include "frontend/frontend.hpp"
#include "sema/sema-modern.hpp"

#include <string_view>

namespace zith::sema::modern {

/// The variadic-slice spread markers for one call-like argument list, as
/// derived from the expanded argument descriptors. `marks[i]` is true when the
/// i-th written argument is forwarded as a slice; `count` is the number of such
/// forwards and `index` the source index of the last one (`~size_t{0}` when
/// none).
struct SliceSpreadInfo {
    std::vector<bool> marks;
    size_t count = 0U;
    size_t index = ~static_cast<size_t>(0);
};

/// Scans `args` for `isSliceForwarding` entries and fills `SliceSpreadInfo`.
/// `marker_count` is the number of written arguments (the size of the
/// `argIsSpread` vector), which bounds the marks.
[[nodiscard]] SliceSpreadInfo analyzeSliceSpreads(const std::vector<ExpandedCallArgument> &args,
                                                  size_t marker_count);

/// True when the slice forwards in `info` can be accepted for a call whose last
/// written argument is `last_written_arg` and whose callee is a variadic slice
/// when `target_is_slice`. Rejects more than one forward, or a forward that is
/// not the final argument.
[[nodiscard]] bool sliceSpreadIsValid(const SliceSpreadInfo &info, size_t last_written_arg,
                                      bool target_is_slice) noexcept;

/// Truncates a (possibly qualified or reified) type name at the first `<`.
/// `HashMap<i64,i64>` -> `HashMap`; a name with no `<` is returned unchanged.
[[nodiscard]] std::string_view baseTypeName(std::string_view name) noexcept;

/// Accepts every integer literal the lexer produces, including the explicit radix
/// forms `0x`/`0c`/`0b`. Keeping this in sync with the lexer matters: a literal that
/// is lexed but not recognised here infers as `error` and silently produces no value.
bool looksInteger(std::string_view text);

bool looksFloat(std::string_view text);

/// The `f`/`F`/`f32`/`f64` suffix of a float literal, or empty when the token
/// has none. `f`/`F`/`f32` select f32; `f64` and an unsuffixed literal are f64.
std::string_view floatSuffix(std::string_view text);

bool looksBool(std::string_view text);
bool looksString(std::string_view text);
bool looksChar(std::string_view text);

/// The single decision point for `as` conversions. User-defined casts will become a new
/// branch here rather than a new call site.
enum class CastKind : uint8_t {
    Invalid,
    Identity,
    IntToInt,
    IntToFloat,
    FloatToInt,
    FloatToFloat,
    PtrToPtr
};

[[nodiscard]] CastKind classifyCast(TypeKind from, TypeKind to);

const frontend::Declaration *findDeclarationForResolved(const PerModuleSema &sema,
                                                        const session::ResolvedName &resolved);

} // namespace zith::sema::modern
