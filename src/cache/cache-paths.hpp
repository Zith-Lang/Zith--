#pragma once

#include <string_view>

namespace zith::cache {

/// Disposable artifact directory: regenerable module artifacts (`.zirl`),
/// the manifest, and derived sections. `zithc clean` removes it wholesale.
inline constexpr std::string_view kPersistentCacheDirName = ".zith-cache";

/// Durable identity state (ADR-0066 D2): the `canonical-any` registry that
/// maps a canonical type id to its project-local runtime tag. It lives outside
/// the disposable artifact directory on purpose, so clearing module artifacts
/// (or `zithc clean`) does not erase the stable tag assignments.
inline constexpr std::string_view kDurableIdentityDirName = ".zith-identity";

} // namespace zith::cache
