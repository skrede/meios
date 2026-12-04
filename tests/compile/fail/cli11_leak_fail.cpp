#include "meios/completion.h"

// Names CLI::App without including a CLI11 header after the completion umbrella, so this compiles,
// and its WILL_FAIL test flips, only if a meios-completion header leaks a CLI11 type.
CLI::App leaked;
