# The four string meanings a real vendor description evaluates on its default render, driven
# through a minimized document because the pinned files carrying them are macro fragments: two
# strings added, a string's truth value, substring containment, and the one named split. The
# refusing probes are the ones whose refusal upstream names something an independent
# implementation can also name -- an operand mismatch, a needle that is not text, an index past
# the last field, an empty separator, and a separator that is not text. Then rows spell a
# literal between double quotes, which reads as the single-quoted literal does, then rows negate
# substring containment, then rows split text with the tokenize helper over its default
# separators, a kept empty field, and a separator set given by keyword or as a number, then rows
# repeat a string by an integer count on either side, a boolean or a count at or below zero among
# them, beside the counts both sides refuse: a real, a string, a null and one past 64 bits. The
# next rows order two strings by code point, chained too, beside a string compared for equality
# with a number, which both sides answer, and ordered against one, which both refuse. Then rows
# split on runs of whitespace, ASCII and wider spaces alike, with nothing kept at either end,
# beside the indices past the fields, which both sides refuse. Then rows split with a count,
# by position or as a keyword, a negative count meaning no limit, beside the counts and argument
# shapes both sides refuse: a real, a string, a null, one past 64 bits, an unknown keyword, a
# third argument and a separator given twice. Then rows format a string by % against one
# operand: the real conversions first, ties rounding by the exact binary value (1.2345, 0.125 and
# 2.675) or to even when exact, precisions far past the digits a double carries, an infinity and
# a NaN; then the integer conversions, exact at any width and in every base; then s and c, width
# and precision counting code points. Beside them are the operands, conversions and format strings
# both sides refuse. Two refusals are left to the unit cases: the surrogate code point under c,
# which upstream builds and fails on only when writing its output, so no row can be written; and
# a non-finite real under d, whose upstream text another row's cause already maps to a different
# refusal here. The last rows format against a parenthesized list of values, '*' widths and
# precisions taken from it, then against a mapping by key, then r and a of a number, a boolean and
# None; beside them are the lists too short or too long, the '*' values that are not an integer or
# past the range, the missing keys and the keyed and positional conversions mixed, which both
# sides refuse. A list outside the right operand of a string's % is left out: upstream refuses it
# for the operation and this side for the tuple, which is not the same cause.
STRING_PROBES = ("'x' + 'y'", "'' + 'y'", "'x' + ''", "'' + ''", "name + '_' + type",
                 "'x' + 1", "1 + 'x'", "'x' - 'y'", "'x' / 'y'", "'x' // 'y'", "'x' % 'y'",
                 "'x' ** 'y'",
                 "not ''", "not 'a'", "'' if '' else name + type + '_'",
                 "name + '_' if name else ''", "'' if name else name + type + '_'",
                 "'x' in 'axb'", "'' in 'abc'", "'z' in 'abc'", "1 in 'abc'",
                 "'a b c'.split(' ')", "'a b c'.split(' ')[0]", "'a b c'.split(' ')[-1]",
                 "'a  b'.split(' ')", "' a '.split(' ')", "''.split(' ')", "'abc'.split('x')",
                 "'ab'.split('b')", "'a b c'.split(' ')[3]", "'abc'.split('')",
                 "'a b'.split(1)",
                 "sec_mesh_files['base']['visual']['mesh']['path'].split('/')[-1]",
                 '"x"', "\"x\" + 'y'", "\"x\" == 'x'", '"it\'s"',
                 "'a' not in 'abc'", "'z' not in 'abc'",
                 "xacro.tokenize('a, b;c')[2]", "xacro.tokenize('a b')[1]", "xacro.tokenize('a,,b')[1]",
                 "xacro.tokenize('a,,b', ',', False)[2]", "xacro.tokenize('a-b', sep='-')[1]",
                 "xacro.tokenize('a1b', 1)[1]",
                 "'ab' * 3", "3 * 'ab'", "'ab' * 0", "'ab' * -1", "'ab' * True", "'ab' * 1.0",
                 "True * 'ab'", "'ab' * False", "-1 * 'ab'", "'' * 5", "'é' * 2", "('a' + 'b') * 2",
                 "'ab' * 2 + 'c'", "'' * 9223372036854775807", "'ab' * 'c'", "'ab' * None",
                 "'' * 99999999999999999999", "'ab' * 99999999999999999999",
                 "'a' < 'b'", "'b' <= 'a'", "'abc' > 'ab'", "'B' >= 'a'", "'é' > 'z'",
                 "'a' < 'b' < 'c'", "'' < 'a'", "'a' <= 'a'", "'a' > 'a'", "'b' > 'a' > 'b'",
                 "'Z' < 'a'", "'€' < '😀'", "'a' == 1", "'a' != 1", "'a' < 1", "1 >= 'a'",
                 "'a' < 1.5",
                 "'  a  b '.split()", "'a b\u3000c'.split()[2]", "'a b'.split()", "''.split()",
                 "'a  b'.split(None)", "'  a  b '.split()[1]", "'  a  b '.split()[-2]",
                 "'a\u1680 b'.split(None)[-1]", "'ab'.split()[0]", "'a\xa0b'.split()[1]",
                 "'é ü'.split()[1]", "'a\u205fb'.split()[1]", "'a b'.split(sep=None)[-1]",
                 "' a '.split()[-1]", "'a\u200bb'.split()[0]", "'yes' if ''.split() else 'no'",
                 "'yes' if ' \u3000 '.split() else 'no'", "'yes' if ' a'.split() else 'no'",
                 "'  a  b '.split()[2]", "'  a  b '.split()[-3]", "'   '.split()[0]",
                 "'a b c'.split(' ', 1)", "'a b c'.split(' ', 1)[1]", "'a,b,c'.split(',', 1)[1]",
                 "'a b c'.split(' ', -1)[2]", "'a b'.split(' ', 0)[0]", "'a b c'.split(' ', 1)[0]",
                 "' a  b c'.split(None, 1)[1]", "' a  b c '.split(None, 1)[-1]",
                 "'a b c'.split(sep=' ', maxsplit=1)[1]", "'a b c'.split(maxsplit=1)[1]",
                 "'a b c'.split(' ', True)[1]", "'a b c'.split(' ', False)[0]",
                 "'  a b '.split(None, 0)[0]", "'a b c'.split(maxsplit=-5)[2]", "'a,,b'.split(',', 1)[1]",
                 "'a b'.split(' ', 9)[1]", "'a b'.split(None, 9)[-1]",
                 "'a b c'.split(' ', 9223372036854775807)[2]", "'yes' if '   '.split(None, 0) else 'no'",
                 "'yes' if ''.split(' ', 0) else 'no'", "'a  b'.split(sep=None, maxsplit=1)[1]",
                 "'a'.split(' ', 1.5)", "'a'.split(' ', 'x')", "'a'.split(' ', None)",
                 "'a b'.split(' ', 99999999999999999999)[0]", "'a b'.split(' ', -99999999999999999999)[0]",
                 "'a'.split(nope=1)", "'a'.split(' ', 1, 2)", "'a'.split(' ', sep=' ')",
                 "'a b c'.split(' ', 1)[2]",
                 "'%.3f' % 1.2345", "'%.2f' % 0.125", "'%.2f' % 2.675", "'%.0f' % 0.5",
                 "'%.0f' % 1.5", "'%f' % 2", "'%.1f%%' % 2.25", "'%05.1f' % -2.25",
                 "'%e' % 12345.678", "'%E' % 0.0", "'%g' % 0.0001", "'%g' % 0.00001",
                 "'%g' % 123456789.0", "'%#g' % 1.0", "'%#.0f' % 3.0", "'%+.1f' % 2.0",
                 "'% .1f' % 2.0", "'%-8.2f|' % 1.5", "'%f' % 1e300", "'%f' % True", "'%F' % 1e20",
                 "'%#.0e' % 1.0", "'%#.0g' % 123.0", "'%.0g' % 123.0", "'%G' % 1e-10",
                 "'%010.3e' % -1.5", "'%f' % -0.0", "'%g' % -0.0", "'%g' % 999999.5",
                 "'%.2g' % 9.96", "'%#.3g' % 0.00001", "'%.17g' % 0.1", "'%lf' % 1.5",
                 "'%0-5f|' % 1.5", "'%++f' % 1.5", "'%%%f' % 1", "'%.f' % 2.5", "'%.120f' % 0.1",
                 "'%#g' % 0.0", "'%#.0g' % 0.0", "'%g' % 100000.0", "'%g' % 1000000.0",
                 "'%-+08.2f|' % 3.14159", "'% +f' % 1", "'%.1000f' % 1e-300", "'%.1100g' % 0.1",
                 "'%.50000g' % 0.1", "'%g' % 5e-324", "'%.800e' % 5e-324", "'%.1080f' % 5e-324",
                 "'%#.40g' % 2.5", "'%.40G' % 1e300", "'%#.0G' % 1e300", "'%f' % 2**63",
                 "'%e' % 99999999999999999999", "'%g' % -2**70", "'%f' % 1e999",
                 "'%F' % (1e999 - 1e999)", "'%5.1f' % 1e999", "'%05.1f' % -1e999",
                 "'%+F' % (1e999 - 1e999)", "'%010F' % (1e999 - 1e999)", "'%-010e|' % -1e999",
                 "'% G' % 1e999", "'%#g' % 1e999", "'100%%' % dict(a=1)", "'ab' % 'a b'.split()",
                 "'%f' % 'a'", "'%f' % 10**400", "'abc' % 5", "'%%' % 1", "'%' % 5", "'%y' % 5",
                 "'%f %f' % 1.0", "'%5%' % 1", "'%.' % 1", "'%lll f' % 1", "'%(a)f' % 1",
                 "'%f' % None", "'%f' % 'a b'.split()", "'%f' % dict()",
                 "'%.99999999999999999999f' % 1.0", "'abc' % 'x'", "'%d' % 3.7", "'%d' % -3.7",
                 "'%i' % True", "'%u' % 7", "'%+d' % 5", "'%05d' % -42", "'%x' % 255",
                 "'%#X' % 255", "'%#o' % 8", "'%d' % 10**30", "'%x' % -255", "'%#x' % -255",
                 "'%#010x' % 255", "'%#010x' % -255", "'% d' % 5", "'%.3d' % -5", "'%#.5x' % 255",
                 "'%-6d|' % 5", "'%5.2d' % 3", "'%05.2d' % 3", "'%.0d' % 0", "'%#x' % 0",
                 "'%#o' % 0", "'%x' % True", "'%d' % 1e20", "'%d' % -1e300", "'%i' % 2.5e16",
                 "'%d' % -0.5", "'%d' % -2**63", "'%x' % 2**64", "'%X' % (2**64 - 1)",
                 "'%o' % 2**70", "'%#o' % -2**70", "'%x' % -2**64", "'%d' % 2**63",
                 "'%#X' % 3**100", "'%o' % 7**60", "'%x' % (2**200 + 2**33 + 5)", "'%s' % 1.5",
                 "'%s' % True", "'%s' % None", "'%5s|' % 'ab'", "'%-5s|' % 'ab'", "'%.1s' % 'éa'",
                 "'%c' % 65", "'%c' % 'é'", "'%5c|' % 65", "'%.0c|' % 65", "'%05s' % 'a'",
                 "'%+s' % 'a'", "'%.0s|' % 'ab'", "'%s' % 2**64", "'%s' % 1e16", "'%3s|' % 'éé'",
                 "'%c' % 8364", "'%c' % 128512", "'%s' % 'a b'", "'%d' % 'a'", "'%x' % 1.5",
                 "'%x' % 2.0", "'%c' % 'ab'", "'%c' % ''", "'%c' % 3.0", "'%c' % 1114112",
                 "'%c' % -1", "'%c' % 2**70", "'%d %d' % 5", "'%d' % None", "'%o' % 'a'",
                 "'%s-%d' % ('a', 3)", "'%s' % (1,)", "'abc' % ()", "'%s %s' % ('a', 'b')",
                 "'%s' % (1) + 'x'", "'%s %%' % ('a',)", "'%%' % ()", "'%s%s' % ((1), 2)",
                 "'%s-%s' % ('a' if 1 else 'b', 2 * 3)", "'%*d|' % (4, 3)", "'%-*d|' % (4, 3)",
                 "'%*d|' % (-4, 3)", "'%.*f' % (2, 1.005)", "'%.*f' % (-2, 1.005)", "'%*d' % (True, 1)",
                 "'%-*.*f|%s' % (8, 2, 1.5, 'k')", "'%s' % (1, 2,)", "'%s' % ('a', 'b')",
                 "'%s %s' % ('a',)", "'x' % (1, 2)", "'%s' % (1, 2)", "'%*d' % 3", "'%*f' % 5",
                 "'%*d' % ('a', 3)", "'%*d' % (2.5, 1)", "'%.*f' % ('a', 1.0)", "'%*d' % (10**30, 1)",
                 "'%(a)s/%(b)d' % dict(a='x', b=2)", "'abc' % dict(a=1)", "'%(a)s %(a)s' % dict(a=1)",
                 "'%(a)05.1f|' % dict(a=2.25)", "'%(z)s' % dict(a=1)", "'%(a(b))s' % dict(a=1)",
                 "'%(a)s %s' % dict(a=1)", "'%(a)*d' % dict(a=1)", "'%(a)s' % ('x',)", "'%(a)s' % 'x'",
                 "'%(a)s' % 1", "'%(a' % dict(a=1)",
                 "'%r' % 1.5", "'%a' % 2", "'%r' % None", "'%r' % True", "'%5r|' % 1.5", "'%.2r' % 1.5",
                 "'%r' % 10**30", "'%r' % (1,)")
