#ifndef HPP_GUARD_MEIOS_CLI_APP_H
#define HPP_GUARD_MEIOS_CLI_APP_H

#include <string>
#include <vector>

namespace meios::cli
{

// Free of CLI11 types, so the drift test compares the parser surface to the completion surface without linking
// CLI11, which stays private to the tool.
struct parser_surface_entry
{
    std::string name;
    std::vector<std::string> flags;
    std::vector<std::string> positionals;
};

int run(int argc, char **argv);

std::vector<parser_surface_entry> registered_surface();

}

#endif
