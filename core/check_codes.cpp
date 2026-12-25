// check-codes FILE: says every line of a table of codes that the plugin would not take (codes/README.md).
#include "Fault.h"

#include <cstdio>
#include <fstream>
#include <iterator>

int main(int argc, char** argv) {
    std::ifstream file(argc == 2 ? argv[1] : "");
    if (!file) return std::fprintf(stderr, "check-codes FILE\n"), 2;
    std::vector<std::string> wrong;
    const auto codes = diag::Codes::read({std::istreambuf_iterator<char>(file), {}}, &wrong);
    for (const auto& one : wrong) std::printf("%s\n", one.c_str());
    std::printf("%s: %zu codes, %zu problems\n", codes.car().c_str(), codes.size(), wrong.size());
    return wrong.empty() ? 0 : 1;
}
