#pragma once

#include <string>
#include <vector>

namespace pf {

// One line of an operations file:
//   I <key>      insert
//   G <key>      get
//   D <key>      delete
//   S <lo> <hi>  range scan (B+tree only)
struct Op {
    char type;
    int key;  // lo for a range scan
    int hi;   // only used by S
};

std::vector<Op> ReadOps(const std::string& path);

}  // namespace pf
