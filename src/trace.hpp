#pragma once

#include <string>
#include <vector>

namespace pf {

// One page access: the page id and 'R' (read) or 'W' (write).
struct Access {
    int page;
    char mode;
};

// Reads a trace file with one "<page_id> <R|W>" per line.
// Blank lines and lines starting with '#' are skipped.
std::vector<Access> ReadTrace(const std::string& path);

}  // namespace pf
