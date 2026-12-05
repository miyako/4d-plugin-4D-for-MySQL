#ifndef FDM_FIXTURES_H
#define FDM_FIXTURES_H

#include <fstream>
#include <iterator>
#include <string>

#ifndef FDM_FIXTURES_DIR
#error "FDM_FIXTURES_DIR must be defined by the build"
#endif

inline std::string read_fixture(const std::string& name) {
    std::ifstream in(std::string(FDM_FIXTURES_DIR) + "/" + name, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
}

#endif
