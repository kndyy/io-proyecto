#pragma once

#include "simulator.hpp"

#include <cstdint>
#include <string>

namespace io1 {

struct Options {
    std::uint64_t seed = 20261106;
    int maxEvals = 1000;
    int phaseGlobal = -1;
};

struct Outcome {
    Candidate candidate;
    Result result;
    int batchLimit = 1;
    long long evals = 0;
    std::string strategy;
};

}
