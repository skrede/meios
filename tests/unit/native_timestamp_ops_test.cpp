#include "native_yaml_probe.h"

#include <meios/xacro.h>

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <cstddef>
#include <string_view>
#include <initializer_list>

#ifdef MEIOS_TEST_HAS_YAML

namespace
{

constexpr std::string_view stamps = "d: 2020-01-02\ne: 2020-01-02\nf: 2020-01-03\nn: 2020-01-02 00:00:00\nm: 2020-01-02 02:00:00\n"
                                    "a: 2020-01-02 03:00:00+01:00\nb: 2020-01-02 02:00:00Z\nl: [2020-01-02]\nk: {'2020-01-02': 1}\n";

constexpr meios::eval_policy policies[] = {meios::eval_policy::fail, meios::eval_policy::warn, meios::eval_policy::skip};

std::string spelled(std::string_view expression)
{
    std::string out = "${";
    for(std::size_t at = 0; at < expression.size(); ++at)
        out += expression.substr(at, 2) == "c[" ? std::string("xacro.load_yaml(params_file)") : std::string(1, expression[at]);
    return out + '}';
}

native_yaml_test::run evaluated(std::string_view expression, meios::eval_policy policy)
{
    return native_yaml_test::substitute(stamps, meios::evaluator_limits{}, policy, spelled(expression));
}

std::string rendered(std::string_view expression)
{
    const native_yaml_test::run out = evaluated(expression, meios::eval_policy::fail);
    return out.survived ? out.text.substr(std::string_view("value ").size()) : "<refused>";
}

void require_renders(std::initializer_list<std::string_view> expressions, std::string_view expected)
{
    for(std::string_view expression : expressions)
    {
        INFO("expression [" << expression << ']');
        CHECK(rendered(expression) == expected);
    }
}

void require_errors(std::initializer_list<std::string_view> expressions)
{
    for(std::string_view expression : expressions)
        for(const meios::eval_policy policy : policies)
        {
            INFO("expression [" << expression << ']');
            const native_yaml_test::run out = evaluated(expression, policy);
            CHECK_FALSE(out.survived);
            REQUIRE(out.messages.size() == 1);
            CHECK(out.messages.front().find("eval-python") == std::string::npos);
        }
}

}

TEST_CASE("two dates are equal when their fields are, and a date equals no text", "[native][yaml][timestamp]")
{
    require_renders({"c['d'] == c['e']", "c['d'] != c['f']", "c['d'] in c['l']", "c['l'] == [c['d']]", "[c['d']] == [c['e']]"}, "True");
    require_renders({"c['d'] == c['f']", "c['d'] == '2020-01-02'", "'2020-01-02' in c['l']", "c['d'] == 1", "c['d'] == None"}, "False");
}

TEST_CASE("two aware datetimes are equal when they name one instant, and a naive datetime equals neither", "[native][yaml][timestamp]")
{
    require_renders({"c['a'] == c['b']", "c['b'] == c['a']", "c['m'] != c['b']"}, "True");
    require_renders({"c['m'] == c['b']", "c['m'] == c['a']", "c['d'] == c['n']", "c['n'] == c['d']", "c['a'] != c['b']"}, "False");
}

TEST_CASE("dates order among dates, naive datetimes among naive ones and aware datetimes by instant", "[native][yaml][timestamp]")
{
    require_renders({"c['d'] < c['f']", "c['f'] > c['d']", "c['d'] <= c['e']", "c['n'] < c['m']", "c['a'] <= c['b']", "c['a'] >= c['b']"}, "True");
    require_renders({"c['f'] < c['d']", "c['a'] < c['b']", "c['b'] > c['a']"}, "False");
    require_renders({"max(c['d'], c['f'])", "max(c['f'], c['d'], c['e'])"}, "2020-01-03");
    require_renders({"min(c['f'], c['d'])"}, "2020-01-02");
}

TEST_CASE("a timestamp ordered against another kind refuses as an error under every policy", "[native][yaml][timestamp]")
{
    require_errors({"c['d'] < c['n']", "c['a'] < c['n']", "c['n'] > c['a']", "c['d'] < '3'", "c['d'] < 1", "1 < c['d']", "c['d'] < None", "max(c['d'], c['n'])", "max(1, c['d'])"});
}

TEST_CASE("a date or a datetime is in no mapping, and in none whose text key spells it", "[native][yaml][timestamp]")
{
    require_renders({"c['d'] in c['k']", "c['n'] in c['k']", "c['a'] in c['k']", "'2020-01-02' not in c['k']"}, "False");
    require_renders({"c['d'] not in c['k']", "c['n'] not in c['k']", "c['a'] not in c['k']", "'2020-01-02' in c['k']"}, "True");
    require_errors({"1 in c['k']", "True in c['k']", "None in c['k']", "c['l'] in c['k']", "c['k'] in c['k']", "c['k'].keys() in c['k']"});
}

TEST_CASE("a timestamp writes its str form wherever text is asked for", "[native][yaml][timestamp]")
{
    require_renders({"str(c['d'])", "'%s' % c['d']", "'%s' % (c['d'],)"}, "2020-01-02");
    require_renders({"'%s' % c['a']"}, "2020-01-02 03:00:00+01:00");
    require_renders({"str(c['l'])", "'%s' % [c['d']]"}, "[datetime.date(2020, 1, 2)]");
    require_renders({"'%r' % c['d']"}, "datetime.date(2020, 1, 2)");
}

TEST_CASE("a use Python refuses with a type error refuses as an error under every policy", "[native][yaml][timestamp]")
{
    require_errors({"len(c['d'])", "list(c['d'])", "c['d'][0]", "[x for x in c['d']]", "max(c['d'])", "min(c['d'])", "-c['d']", "+c['d']", "abs(c['d'])"});
    require_errors({"int(c['d'])", "float(c['d'])", "math.floor(c['d'])", "c['d'] * 2", "2 * c['d']", "c['d'] ** 2", "c['d'] / 2", "c['d'] // 2", "c['d'] % 2"});
    require_errors({"c['d'] | 1", "1 & c['d']", "c['d'] ^ c['e']", "c['d'] << 1", "1 >> c['n']", "~c['d']"});
    require_errors({"c['d'] + 1", "1 + c['d']", "c['d'] - 1", "c['d'] + c['e']", "c['d'] - c['n']", "c['n'] - c['a']", "1 in c['d']", "c['d'] in c['d']"});
}

TEST_CASE("a member, a method and the difference of two of one sort refuse as unsupported, naming eval-python", "[native][yaml][timestamp]")
{
    for(std::string_view expression : {"c['d'].year", "c['d'].strftime('%Y')", "c['d'] - c['e']", "c['n'] - c['m']", "c['a'] - c['b']", "'{}'.format(c['d'])"})
    {
        INFO("expression [" << expression << ']');
        const native_yaml_test::run refused = evaluated(expression, meios::eval_policy::fail);
        CHECK_FALSE(refused.survived);
        REQUIRE(refused.messages.size() == 1);
        CHECK(refused.messages.front().find("eval-python") != std::string::npos);
        const native_yaml_test::run kept = evaluated(expression, meios::eval_policy::skip);
        CHECK(kept.survived);
        CHECK(kept.text == "value " + spelled(expression));
    }
}

#endif
