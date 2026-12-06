#ifndef HPP_GUARD_MEIOS_CLI_REGISTER_SCANNERS_H
#define HPP_GUARD_MEIOS_CLI_REGISTER_SCANNERS_H

namespace meios
{
class scanner_registry;
}

namespace meios::cli
{

// Registers only the scanners the CLI was linked against, so it depends on no scanner it was not built with.
void register_scanners(scanner_registry &registry);

}

#endif
