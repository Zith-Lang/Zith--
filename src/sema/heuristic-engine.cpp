#include "sema/heuristic-engine.hpp"
#include "diagnostics/error-codes.hpp"
#include "support/text-similarity.hpp"

#include <algorithm>
#include <limits>

namespace zith::sema {

namespace err = diagnostics::err;

std::string_view HeuristicEngine::findBestMatch(std::string_view target,
                                                const symbols::SymbolTable &syms) {
    std::string_view best;
    size_t best_dist = std::numeric_limits<size_t>::max();

    for (size_t i = 0; i < syms.symbolCount(); ++i) {
        auto &data    = syms.get(static_cast<symbols::SymId>(i));
        auto sym_name = syms.interner().lookup(data.name);
        if (sym_name.empty())
            continue;
        size_t dist     = support::levenshteinDistance(target, sym_name);
        size_t max_dist = std::max(target.size(), sym_name.size()) / 3 + 1;
        if (dist < best_dist && dist <= max_dist) {
            best_dist = dist;
            best      = sym_name;
        }
    }
    return best;
}

void HeuristicEngine::generate(const diagnostics::Diagnostic &diag, symbols::SymbolTable &syms,
                               memory::DynArray<std::string> &out_suggestions) const {
    switch (diag.code) {
    case err::UndefinedIdent: {
        auto start = diag.message.find('\'');
        auto end   = diag.message.rfind('\'');
        if (start != std::string::npos && end > start) {
            std::string_view unknown(diag.message.data() + start + 1, end - start - 1);
            std::string_view best = findBestMatch(unknown, syms);
            if (!best.empty() && best != unknown) {
                out_suggestions.push(std::string("did you mean '") + std::string(best) + "'?");
            }
        }
        break;
    }

    case err::TypeMismatch: {
        out_suggestions.push("use an explicit cast with `as <type>` or convert via a method");
        break;
    }
    default:
        break;
    }
}

} // namespace zith::sema
