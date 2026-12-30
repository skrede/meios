#ifndef HPP_GUARD_MEIOS_CLI_INFO_LOOPS_H
#define HPP_GUARD_MEIOS_CLI_INFO_LOOPS_H

#include "meios/model/model.h"

#include <iosfwd>

namespace meios::cli
{

void print_loops(const model<double> &robot, std::ostream &out);

void write_loops_json(const model<double> &robot, std::ostream &out);

}

#endif
