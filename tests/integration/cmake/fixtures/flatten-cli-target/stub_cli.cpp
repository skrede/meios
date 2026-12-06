#include <cstring>
#include <iostream>

// The flatten step publishes what the verb prints, so a document nothing else in the tree carries shows which
// binary the step ran.
int main(int argc, char **argv)
{
    if(argc < 2 || std::strcmp(argv[1], "flatten") != 0)
    {
        std::cerr << "stub: expected the flatten verb\n";
        return 2;
    }
    std::cout << "<robot name=\"harness_stub_cli\"/>\n";
    return 0;
}
