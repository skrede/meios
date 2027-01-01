#include "list_probe.h"

#include <meios/xacro.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <string_view>

using lists::resolve;
using lists::check_errors;
using lists::check_renders;
using lists::check_exhausts;
using lists::check_unsupported;

TEST_CASE("the shift and bitwise operators bind between the comparisons and the sums, as in Python", "[native][bitwise]")
{
    check_renders({{"5 & 3 | 8 ^ 1", "9"}, {"6 & 3 == 2", "True"}, {"1 | 2 == 3", "True"}, {"1 | 2 in [3]", "True"}, {"1 << 2 + 1", "8"}, {"1 + 2 << 1", "6"},
                   {"8 ^ 5 & 3", "9"}, {"1 | 1 << 2", "5"}, {"6 & 1 << 1 + 1", "4"}, {"1 | 2 is not None", "True"}, {"3 == 1 | 2", "True"}, {"2 * 3 & 4", "4"}});
    check_renders({{"1 << 2 << 3", "32"}, {"256 >> 2 >> 1", "32"}, {"1 << 3 >> 1", "4"}, {"1 | 2 | 4", "7"}, {"7 ^ 2 ^ 1", "4"}, {"7 & 6 & 3", "2"}, {"1 | 6 & 3 | 8", "11"}});
}

TEST_CASE("the complement binds as a sign does", "[native][bitwise]")
{
    check_renders({{"~5", "-6"}, {"~0", "-1"}, {"2 ** ~1", "0.25"}, {"~2 ** 2", "-5"}, {"-~5", "6"}, {"~-5", "4"}, {"~~5", "5"}, {"~+5", "-6"}, {"- 1 << 2", "-4"}, {"not ~-1", "True"},
                   {"3 - ~1", "5"}, {"2 * ~1", "-4"}});
}

TEST_CASE("two booleans give a boolean under the bitwise operators and an integer otherwise", "[native][bitwise]")
{
    check_renders({{"True & False", "False"}, {"True | False", "True"}, {"True ^ True", "False"}, {"True & 1", "1"}, {"True | 2", "3"}, {"1 ^ True", "0"}, {"True << 1", "2"},
                   {"1 << True", "2"}, {"True >> False", "1"}, {"~True", "-2"}, {"~False", "-1"}});
}

TEST_CASE("a right shift floors, and a shift of any length answers where its value is held", "[native][bitwise]")
{
    check_renders({{"1 << 2", "4"}, {"-7 >> 1", "-4"}, {"7 >> 1", "3"}, {"1 << 0", "1"}, {"5 >> 63", "0"}, {"-5 >> 63", "-1"}, {"5 >> 64", "0"}, {"-5 >> 64", "-1"}});
    check_renders({{"5 >> 10 ** 30", "0"}, {"-5 >> 10 ** 30", "-1"}, {"0 << 10 ** 30", "0"}, {"0 >> 10 ** 30", "0"}, {"0 << 9223372036854775807", "0"}, {"False << 99999", "0"}});
}

TEST_CASE("a negative shift count refuses under every policy", "[native][bitwise]")
{
    check_errors({{"1 << -1", "negative shift count"}, {"1 >> -1", "negative shift count"}, {"0 << -1", "negative shift count"}, {"0 >> -(10 ** 30)", "negative shift count"}});
}

TEST_CASE("an operand that is no integer refuses, naming the operator and the kind", "[native][bitwise]")
{
    check_errors({{"1.0 << 1", "the '<<' operator takes integers, not a real"}, {"1 >> 1.0", "the '>>' operator takes integers, not a real"},
                  {"1.5 << -1", "the '<<' operator takes integers, not a real"}, {"2.0 & 1", "the '&' operator takes integers, not a real"},
                  {"'a' | 1", "the '|' operator takes integers, not a string"}, {"1 ^ 'a'", "the '^' operator takes integers, not a string"},
                  {"xs & xs", "the '&' operator takes integers, not a sequence"}, {"None | 1", "the '|' operator takes integers, not a null"},
                  {"True | None", "the '|' operator takes integers, not a null"}, {"dict(a=1) & dict(b=2)", "the '&' operator takes integers, not a mapping"},
                  {"dict(a=1) | 1", "the '|' operator takes integers, not a mapping"}, {"kit.keys() << 1", "the '<<' operator takes integers, not the result of keys()"}});
    check_errors({{"~1.0", "the '~' operator takes an integer, not a real"}, {"~'a'", "the '~' operator takes an integer, not a string"},
                  {"~xs", "the '~' operator takes an integer, not a sequence"}, {"~None", "the '~' operator takes an integer, not a null"},
                  {"~kit", "the '~' operator takes an integer, not a mapping"}, {"~kit.keys()", "the '~' operator takes an integer, not the result of keys()"}});
}

TEST_CASE("the union of two mappings is left to Python", "[native][bitwise]")
{
    check_unsupported({{"dict(a=1) | dict(b=2)", "'|' of two mappings"}, {"kit | kit", "'|' of two mappings"}});
}

TEST_CASE("a left shift past the digit ceiling halts before its work, and one just past it on its result", "[native][bitwise][ceilings]")
{
    CHECK(resolve("1 << 14284").text.size() == 4300);
    CHECK(resolve("-1 << 14284").text.size() == 4301);
    for(const std::string_view huge : {"1 << 14285", "-1 << 14285", "1 << 9223372036854775807", "1 << 10 ** 30", "2 ** 70 << 14284"})
        check_exhausts(huge, {}, "left shift would produce");
    check_exhausts("15 << 14281", {}, "left shift produced");
    check_exhausts("1 << 20000 >> 19999", {}, "left shift would produce");
}

TEST_CASE("the operators compute wherever an expression stands", "[native][bitwise]")
{
    check_renders({{"[x for x in [1, 2, 3, 4] if x & 1]", "[1, 3]"}, {"[x << 1 for x in xs]", "[2, 4, 6, 8]"}, {"xs[1 | 0]", "2"}, {"xs[~0]", "4"}, {"xs[:1 << 1]", "[1, 2]"},
                   {"max(1 | 2, 4 >> 1)", "3"}, {"dict(a=1 | 2)['a']", "3"}, {"(1 | 2) * 2", "6"}, {"1 if 2 & 1 else 3", "3"}, {"kit.b << 2", "4"}, {"'%d' % (1 << 4)", "16"}});
}

TEST_CASE("a malformed use of an operator refuses, taken or not", "[native][bitwise][syntax]")
{
    check_errors({{"1 <<", "where an operand is expected"}, {"1 & & 2", "unexpected '&'"}, {"1 ~ 2", "unexpected '~'"}, {"| 1", "unexpected '|'"}, {"~", "where an operand is expected"},
                  {"1 | not 2", "'not'"}, {"~not 1", "'not'"}, {"1 <<= 2", "'='"}});
    check_errors({{"2 if True else 1 & & 2", "unexpected '&'"}, {"2 if True else 1 ~ 2", "unexpected '~'"}, {"2 if True else str(a <<= 1)", "'='"},
                  {"2 if True else str(a += 1)", "'='"}, {"2 if True else str(=1)", "'='"}});
    check_renders({{"2 if True else a << 1", "2"}, {"2 if True else ~a | b ^ c & d", "2"}, {"False and 1 | 1.5", "False"}});
}

TEST_CASE("a construct only Python reads beside an operator refuses in an arm not taken, as beside a sum", "[native][bitwise][syntax]")
{
    for(const std::string_view op : {"|", "&", "^", "<<", ">>", "+"})
        for(const std::string_view form : {"a OP (lambda: 1)", "(x OP 1 for x in b)", "f(x OP 1 for x in b)", "[x OP y for x, y in b]", "[x OP y for x in b for y in c]", "a OP ('x' 'y')"})
        {
            std::string expression = "2 if True else " + std::string(form);
            expression.replace(expression.find("OP"), 2, op);
            check_unsupported({{expression, "use eval-python"}});
        }
    check_unsupported({{"2 if True else ~(lambda: 1)", "a lambda"}});
    check_errors({{"2 if True else a | f(*b)", "unexpected '*'"}, {"2 if True else a | (y := 1)", "unexpected ':'"}});
    check_renders({{"2 if True else a @ (lambda: 1)", "2"}});
}
