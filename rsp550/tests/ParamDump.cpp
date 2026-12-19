// Prints every algorithm's parameter table (input for tools/gen_sysex_map.py).
#include "Algorithm.h"
#include <cstdio>
#include <cstdlib>

int main (int argc, char** argv)
{
    for (int n = 161; n <= 199; ++n)
    {
        if (argc > 1 && std::atoi (argv[1]) != n) continue;
        auto a = rsp::createAlgorithm (n);
        std::printf ("ALG %d %s\n", n, a->name().c_str());
        int i = 0;
        for (const auto& d : a->params())
            std::printf ("  %2d %-14s %-22s %d..%d def%d%s\n", i++, d.id.c_str(), d.label.c_str(), d.min, d.max, d.def, d.isSwitch ? " SW" : "");
    }
}
