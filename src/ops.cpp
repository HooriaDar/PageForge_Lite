#include "ops.hpp"

#include <fstream>
#include <sstream>
#include <stdexcept>

namespace pf {

std::vector<Op> ReadOps(const std::string& path) {
    std::ifstream in(path);
    if (!in) {
        throw std::runtime_error("cannot open operations file: " + path);
    }

    std::vector<Op> ops;
    std::string line;
    int line_no = 0;
    while (std::getline(in, line)) {
        ++line_no;
        std::size_t first = line.find_first_not_of(" \t\r");
        if (first == std::string::npos || line[first] == '#') {
            continue;
        }

        std::istringstream fields(line);
        std::string type;
        Op op{' ', 0, 0};
        bool ok = static_cast<bool>(fields >> type >> op.key) && type.size() == 1;
        if (ok) {
            op.type = type[0];
            if (op.type == 'S') {
                ok = static_cast<bool>(fields >> op.hi);
            } else if (op.type != 'I' && op.type != 'G' && op.type != 'D') {
                ok = false;
            }
        }

        std::string extra;
        if (ok && (fields >> extra) && extra[0] != '#') {
            ok = false;
        }
        if (!ok) {
            throw std::runtime_error("bad operation on line " + std::to_string(line_no) + ": " + line);
        }
        ops.push_back(op);
    }
    return ops;
}

}  // namespace pf
