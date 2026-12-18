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
                 "x[]", "0 for for d in [1]", "*", "x = 1"]

# `[a for (a, b) in c]` compiles, but the built-in evaluator leaves an unpacking loop to
# eval-python and refuses it wherever it stands, so it is no member here.
ARM_WELLFORMED = ["x.y", "not 1", "not not 1", "1 is not 2", "1 not in []", "1 and not 2",
                  "1 if not 2 else not 3", "x[::]", "x[1:2,]", "x[not 1:]", "f(a=1)", "f(a=not 1)",
                  "f(1, a=2)", "f()", "f(1,)", "()", "(1,)", "[]", "[1,]", "[a for a in b if c]", "undefined_x"]
