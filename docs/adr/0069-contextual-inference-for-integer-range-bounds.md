# Contextual Inference for Integer Range Bounds

Status: accepted, implemented for Zith--.

When exactly one range bound is an unsuffixed integer literal, including a
unary-negated literal, and the other bound has an integer type, the literal
adopts that type only when its mathematical value is representable. Two
unsuffixed bounds keep the default `i32` type, explicit incompatible bounds
remain errors, and a `when` subject never chooses the bounds' type. The parser
places the range separator above `in` but below arithmetic operators, so
`value in 0..upper + 1` keeps the arithmetic in the upper bound. Unary sign
still binds more tightly than the range separator, so `-n..m` keeps a negative
lower bound rather than treating the range as the operand of unary minus.
