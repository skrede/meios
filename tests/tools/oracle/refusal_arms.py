"""Carriers that place a fragment where nothing evaluates it: an arm never taken, an operand a
short circuit never reaches, the element of a loop over nothing. A malformed fragment must still
refuse there; a well-formed one must evaluate, whatever names it reads.
"""

ARM_CARRIERS = [
    ("2 if True else (", ")"),
    ("(", ") if False else 2"),
    ("False and (", ")"),
    ("True or (", ")"),
    ("[", " for x in []]"),
]

ARM_MALFORMED = [".l", "(1]", "[1", "1)", "1 < not 2", "-not 1", "1 + not 2", "1 if 0", "1 else 2",
                 "x[]", "0 for for d in [1]", "*", "x = 1",
                 "(a @ b}", "a @ (b", "$", "?", "`", "`a`", "a $ b", "a ? b : c", "a @ ~(1", "{1: (2}",
                 "a @ {b", "a @ [b}", "a @ b)", "a @ b]", "a @ b}", "a @ b;", "a @ \\ b", "a @ !b", "a @ b if c",
                 "a @ b else c", "a @ (b if c)", "{a @ b if c: d}", "a @ b if c else d else e", "a @ (b if c, d)",
                 "07", "0_7", "1__0", "0b2", "1e", "0x", "1_", "1e+", "a @ 1e", "a | 07", "~0x", "{1: 0b2}",
                 "b'a\\'b' (1]", "[b'a\\'b', (1]",
                 "1 <<", "1 & & 2", "1 ~ 2", "| 1", "~", "1 | not 2", "~not 1", "1 <<= 2", "f(a <<= 1)", "f(a += 1)", "f(=1)"]

# `[a for (a, b) in c]` compiles, but the built-in evaluator leaves an unpacking loop to
# eval-python and refuses it wherever it stands, so it is no member here.
ARM_WELLFORMED = ["x.y", "not 1", "not not 1", "1 is not 2", "1 not in []", "1 and not 2",
                  "1 if not 2 else not 3", "x[::]", "x[1:2,]", "x[not 1:]", "f(a=1)", "f(a=not 1)",
                  "f(1, a=2)", "f()", "f(1,)", "()", "(1,)", "[]", "[1,]", "[a for a in b if c]", "undefined_x",
                  "00", "0e0", "09.5", "1.", ".5", "1e5", "1E+5", "1_000", "0x1F", "0X1f", "0o17", "0b1", "1j",
                  "1.5j", "1e999", "b'x'", "b'\\''", "b'a\\'b'", "b\"it\\\"s\"", "rb'\\''", "br'a\\'b'",
                  "[b'a\\'b', 1]",
                  "a | b", "a & b ^ c", "~a", "a << 1 >> 2", "2 ** ~1", "-~1", "not ~1", "1 is not ~2"]

# A fragment in the other two carriers stands before the taken part, so the parser reads it first and stops at its
# unread character; only these three leave such a fragment where the walk alone judges it.
ARM_UNREAD_CARRIERS = [ARM_CARRIERS[0], ARM_CARRIERS[2], ARM_CARRIERS[3]]

ARM_UNREAD = ["a @ b", "a @ b << 1 >> 2", "{1: 2}", "{1: (2)}", "a @ {}", "a @ {1, 2}",
              "a @ {**b}", "a @ {k: v for k, v in b}", "a @ {x for x in b if x}", "a @ {1 if b else 2: 3}",
              "a @ (lambda: 1)", "a @ (lambda x, y=1: x if y else 2)", "a @ ('x' 'y')", "a @ f(*b, **c)",
              "a @ (x for x in b if x)", "a @ (y := 1)", "a @ ...", "a @ b[1:2]", "a @ b[c if d else e:]",
              "a @ b if c else d", "a @ (b if c else d @ e)", "a @ {'$': '?'}", "a @ '`'", "a @ f'{b!r}'", "a @ b'x'",
              "a @ 0x1F", "a @ 1j", "a @ [x for x in b if x if c]", "a @ -b", "not a @ b", "a @ b is not c",
              "a @ b not in c", "{a: b}[a] @ c", "a @ b'\\''", "a @ rb'\\''"]
