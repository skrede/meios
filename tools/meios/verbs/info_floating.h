#ifndef HPP_GUARD_MEIOS_CLI_INFO_FLOATING_H
#define HPP_GUARD_MEIOS_CLI_INFO_FLOATING_H

#include "meios/model/model.h"

#include <iosfwd>

namespace meios::cli
{

void print_floating_roots(const model<double> &robot, std::ostream &out);

void write_floating_roots_json(const model<double> &robot, std::ostream &out);

}

#endif
