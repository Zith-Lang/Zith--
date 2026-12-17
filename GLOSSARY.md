# Zith

This glossary records terminology for the full Zith language design. Zith and Zith-- are sibling languages with separate contracts; these terms do not define Zith--.

## Error handling

**Fallible**:
A capability trait for a type with valid and invalid states.
_Avoid_: Failable

**Error**:
A marker capability that classifies an invalid value as an error; `Nil` is invalid but is not an error.

**catch**:
A handler for invalid outcomes whose types implement `Error`; it does not handle `Nil`.
_Avoid_: fail (for this handler)
