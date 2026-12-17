#pragma once

#include "frontend/frontend.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace zith::frontend {

void lex(FrontendSnapshot &snapshot);
void parseCst(FrontendSnapshot &snapshot);
void lowerAst(FrontendSnapshot &snapshot);

[[nodiscard]] std::string_view tokenText(const FrontendSnapshot &snapshot, uint32_t index) noexcept;

[[nodiscard]] bool isPunctuation(const FrontendSnapshot &snapshot, uint32_t index,
                                 char character) noexcept;

[[nodiscard]] bool matchesToken(const FrontendSnapshot &snapshot, uint32_t index,
                                std::string_view text) noexcept;

[[nodiscard]] std::optional<DeclKind> declarationKind(std::string_view word) noexcept;

/// Parses a valid function-kind prefix: `fn`, `const fn`, `raw fn`, or `extern fn`.
/// Returns nullopt without consuming tokens when the current token is not `fn` or
/// a kind prefix followed by `fn`.
[[nodiscard]] std::optional<FunctionKind> functionKindPrefix(const FrontendSnapshot &snapshot,
                                                             uint32_t &index,
                                                             uint32_t token_count) noexcept;

[[nodiscard]] BindingKind bindingKind(std::string_view word) noexcept;

/// Lowers the syntax tree from the token stream into the arena-backed snapshot
/// expression/statement/declaration tables. The class is exposed across the
/// frontend parser TUs; only `frontend.cpp` constructs it.
class AstLowerer {
public:
    explicit AstLowerer(FrontendSnapshot &snapshot);

    void run();

    void skipMacroInvocation();

private:
    static constexpr uint32_t kMaximumParserDepth = 128U;

    class ParserDepthGuard {
    public:
        explicit ParserDepthGuard(AstLowerer &lowerer) noexcept;
        ~ParserDepthGuard();
        ParserDepthGuard(const ParserDepthGuard &)            = delete;
        ParserDepthGuard &operator=(const ParserDepthGuard &) = delete;

        [[nodiscard]] bool entered() const noexcept {
            return entered_;
        }

    private:
        AstLowerer &lowerer_;
        bool entered_ = false;
    };

    [[nodiscard]] std::string_view text(uint32_t index) const noexcept;
    [[nodiscard]] bool punctuation(uint32_t index, char character) const noexcept;
    [[nodiscard]] TextSpan tokenSpan(uint32_t index) const noexcept;
    [[nodiscard]] TextSpan range(uint32_t start, uint32_t end) const noexcept;
    void recoverParserDepthExceeded(uint32_t start);
    [[nodiscard]] ExprId parserDepthErrorExpression(uint32_t start);
    [[nodiscard]] TypeExprId parserDepthErrorType(uint32_t start);

    [[nodiscard]] ExprId addExpression(Expression expression);
    [[nodiscard]] StmtId addStatement(Statement statement);
    [[nodiscard]] TypeExprId addType(TypeExpression type);
    [[nodiscard]] ScopeId addScope(ScopeId parent, TextSpan span);

    static bool ownershipKeyword(std::string_view word, OwnershipKind &out) noexcept;

    [[nodiscard]] TypeExprId parseType();
    [[nodiscard]] ExprId parseCallArgument(bool *is_spread = nullptr);
    /// Parses one struct-literal field value. With `generic_postfix` false, a
    /// `_` builds an explicit `ExprKind::Placeholder`; with it true and
    /// `named_field` true, a `_` goes through `parsePrimary()` (the postfix
    /// `name<...>{...}` rule). Anything else falls back to `parseExpression()`.
    [[nodiscard]] ExprId parseStructFieldValue(bool generic_postfix, bool named_field);
    /// Consumes a `Name { ... }` field list, filling `struct_lit.field_names`
    /// and `struct_lit.operands`. `diagnose_mix` reports positional/named
    /// mixing (false for the postfix `name<...>{...}` variant).
    void parseStructLiteralFields(Expression &struct_lit, uint32_t start, bool diagnose_mix,
                                  bool generic_postfix);
    /// Consumes the `}` closing a `{ ... }` struct literal at the current
    /// position (or reports "expected '}'" at `start`) and then parses any
    /// postfix that follows the literal.
    [[nodiscard]] ExprId finishStructLiteral(Expression struct_lit, uint32_t start);
    [[nodiscard]] ExprId parsePrimary();
    /// Parses `fn (params): R { body }` / `fn (params) { body }` in expression
    /// position. The literal has no captures and lowers to a synthesized local
    /// function whose address is the literal's value.
    [[nodiscard]] ExprId parseFunctionLiteral();
    [[nodiscard]] bool isOperatorToken(std::string_view op) const noexcept;
    [[nodiscard]] bool isGenericApplication() const noexcept;
    /// Scans a balanced `<...>` starting at `from` (the `<`) and returns the
    /// index of its closing `>`, or nullopt when the angles are unbalanced or
    /// the token stream ends first.
    [[nodiscard]] std::optional<uint32_t> scanBalancedAngles(uint32_t from) const noexcept;
    /// Consumes `<`, a comma-separated `parseType()` list, and the closing `>`,
    /// appending each type to `dest`. Reports `diagnostic` when `>` is missing.
    void parseAngleList(std::vector<TypeExprId> &dest, uint32_t start,
                        std::string_view diagnostic);
    [[nodiscard]] bool isKeywordToken(std::string_view word) const noexcept;
    [[nodiscard]] bool isVisibilityPrefix() const noexcept;
    [[nodiscard]] std::optional<FunctionKind> functionKindPrefix();
    [[nodiscard]] std::vector<Attribute> parseAttributes();
    [[nodiscard]] bool isRangeDotAt(uint32_t offset) const noexcept;
    [[nodiscard]] bool isRangeOpenAt(uint32_t offset) const noexcept;
    [[nodiscard]] ExprId parseAttributeValue();
    [[nodiscard]] ExprId parsePostfix(ExprId result, uint32_t start, bool stop_before_call = false);

    static constexpr const char *kIntrinsicNames[] = {
        "offsetOf",  "alignOf",  "sizeOf",        "fields",      "hasTrait",    "struct",
        "component", "union",    "enum",          "nullable",    "primitive",   "allocate",
        "pack",      "toStruct", "toPack",        "appendField", "removeField", "appendMethod",
        "file",      "line",     "fnName",        "location",    "ok",          "err",
        "lengthOf",  "ptrOf",    "canonicalType", "assert",      "check",       "log",
    };

    static bool isIntrinsicName(std::string_view name) noexcept;
    [[nodiscard]] static int precedence(std::string_view op) noexcept;
    static constexpr int kRangePrecedence = 6;
    static constexpr int kUnaryPrecedence = 12;
    [[nodiscard]] static bool isAssignmentOp(std::string_view op) noexcept;
    [[nodiscard]] static std::string_view compoundBaseOp(std::string_view op) noexcept;

    [[nodiscard]] ExprId parseExpression(int minimum_precedence = 0);
    /// Builds a unary node for `text` whose operand is parsed at unary
    /// precedence; the span runs from `start` to the current position.
    [[nodiscard]] ExprId unaryExpression(uint32_t start, std::string text);
    /// Builds a rejected-operator error node, records `message`, and returns it.
    [[nodiscard]] ExprId rejectedOperatorExpression(uint32_t start, const std::string &spelling,
                                                    std::string message);
    [[nodiscard]] ExprId parseBlock();
    [[nodiscard]] ExprId missingControlBody(std::string_view control,
                                            std::string_view syntax_example);
    /// Parses a `(arg, ...)` list into `out`/`spread_arguments`. `diagnostic`
    /// and `code` describe the missing-`)` report; `diag_start` overrides its
    /// start (nullopt keeps the legacy trailing-token span). With
    /// `open_paren_consumed` the caller already ate the `(`; with
    /// `skip_stray_commas` a stray comma ends the list instead of the `)`.
    void parseArgumentList(std::vector<ExprId> &out, std::vector<bool> &spread_arguments,
                           std::string_view diagnostic = "expected ')' after target arguments",
                           uint32_t code = 1, std::optional<uint32_t> diag_start = std::nullopt,
                           bool open_paren_consumed = false, bool skip_stray_commas = true);
    [[nodiscard]] ExprId parseElseTail(uint32_t start);
    [[nodiscard]] ExprId parseIf();
    [[nodiscard]] ExprId parseWhen();
    void applyLoopLabel(ExprId id, std::string_view label);
    [[nodiscard]] ExprId parseFor();
    /// Parses the optional `label:` written before a loop body (`for`/`while`).
    /// Consumes the identifier and `:` and stores the label on `expression`.
    void parseOptionalLoopLabel(Expression &expression);
    /// Builds the synthetic `true` literal used when a `for` header omits its
    /// condition. The caller passes the span it wants on the literal.
    [[nodiscard]] ExprId syntheticTrueLiteral(TextSpan span);
    /// Wraps a 3-clause `for` in the outer block that runs `init` first:
    /// `{ init; for(cond){ body } step }`. `start` is the `for` keyword index.
    [[nodiscard]] ExprId wrapForInOuterBlock(uint32_t start, Expression for_expr, ExprId cond_expr,
                                             ExprId body, ExprId step_expr, StmtId init_stmt);
    [[nodiscard]] ExprId parseWhile();
    [[nodiscard]] ExprId parseConditionExpression();
    [[nodiscard]] ExprId parseUnparenthesizedCondition();
    [[nodiscard]] bool isFunctionCallStart() const noexcept;
    [[nodiscard]] bool isOperatorAt(uint32_t offset, std::string_view op) const noexcept;
    [[nodiscard]] bool isTagMacroOpen() const noexcept;
    [[nodiscard]] ExprId parseTagMacroCall();
    [[nodiscard]] std::vector<StmtId> parseStatements();

    void lowerImport(uint32_t start, Visibility visibility,
                     const std::vector<Attribute> &attributes);
    void parseImportPath(ImportDecl &import);
    void parseImportDepth(ImportDecl &import);
    void parseImportSelectors(ImportDecl &import);
    /// Consumes the `<identifier>` after an `= extern` alias and stores it on
    /// `declaration`; emits the "requires an identifier" diagnostic when the
    /// next token is not an identifier. `start` anchors that diagnostic.
    void parseExternalSymbolAlias(Declaration &declaration, uint32_t start);
    void lowerMacroDeclaration(uint32_t start, Visibility visibility, bool isRaw, bool isTag,
                               const std::vector<Attribute> &attributes);
    void lowerImplementBlock(uint32_t start, Visibility visibility,
                             const std::vector<Attribute> &attributes);
    DeclId lowerDeclaration(uint32_t start, DeclKind kind, Visibility visibility,
                            std::string ownerName = {}, std::string traitName = {},
                            bool isExtern             = false,
                            FunctionKind functionKind = FunctionKind::Standard,
                            const std::vector<GenericParam> &inheritedParams = {},
                            bool isRawUnion = false, bool suppressTopLevelBindingCheck = false,
                            ScopeId parentScope = {}, const std::string &parentName = {},
                            const std::vector<Attribute> &attributes = {},
                            bool anonymousFunction                   = false);

    bool parseStructField(std::vector<Parameter> &out);
    bool parseInterfaceField(std::vector<Parameter> &out);
    /// Collects the grouped `[a, b, c]` field names of a struct/interface
    /// field. `context` selects the diagnostic wording; the visibility and
    /// mod-depth are applied by the caller after the type is parsed.
    void parseGroupedFieldNames(std::vector<Parameter> &out, std::string_view context);
    /// Appends a finished struct field and consumes the trailing `,` or the
    /// closing `}`; returns false when the field list cannot continue.
    bool finishStructFieldMember(std::vector<Parameter> &out, Parameter field);
    void skipDelimited(char open, char close);
    void skipNestedUnsupportedDeclaration();

    FrontendSnapshot &snapshot_;
    uint32_t token_count_;
    uint32_t index_                   = 0;
    uint32_t parser_depth_            = 0;
    uint32_t next_scope_              = 1;
    bool parser_depth_error_reported_ = false;
    ScopeId root_scope_;
    ScopeId current_scope_;
    bool declaration_is_nominal_        = false;
    bool range_mode_                    = false;
    bool no_range_literal_              = false;
    bool suppress_struct_literal_       = false;
    uint32_t statementCountLocals_      = 1;
    bool expecting_function_body_scope_ = false;
    ScopeId current_function_body_scope_;
    bool current_local_parent_is_state_ = false;
    std::string current_local_parent_name_;
    /// True only while parsing the RHS of a `|>` / `also` stage, where `it`
    /// refers to the current pipeline value.
    bool in_pipe_stage_ = false;
};

} // namespace zith::frontend
