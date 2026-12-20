#include "trace.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>

namespace pf {

void ForEachAccess(const std::string& path, const std::function<void(Access)>& visit) {
    std::ifstream in(path);
    if (!in) {
        throw std::runtime_error("cannot open trace file: " + path);
    }

    std::string line;
    int line_no = 0;
    while (std::getline(in, line)) {
        ++line_no;
        // skip blank lines and comments (also handles \r from Windows files)
        std::size_t first = line.find_first_not_of(" \t\r");
        if (first == std::string::npos || line[first] == '#') {
            continue;
        }

        std::istringstream fields(line);
        int page = 0;
        std::string mode;
        bool ok = static_cast<bool>(fields >> page >> mode) && (mode == "R" || mode == "W");

        // anything after the mode is only allowed if it is a comment
        std::string extra;
        if (ok && (fields >> extra) && extra[0] != '#') {
            ok = false;
        }
        if (!ok) {
            throw std::runtime_error("bad trace line " + std::to_string(line_no) + ": " + line);
        }
        visit({page, mode[0]});
    }
    if (in.bad()) {
        throw std::runtime_error("error reading trace file: " + path);
    }
}

std::vector<Access> ReadTrace(const std::string& path) {
    std::vector<Access> accesses;
    ForEachAccess(path, [&](Access access) { accesses.push_back(access); });
    return accesses;
}

}  // namespace pf
