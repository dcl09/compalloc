#pragma once
#include <set>
#include <string>

struct LiveRange {
  std::set<int> lines;
  std::set<int> defs;
  std::set<int> uses;

  bool intersects(const LiveRange &other) const {
    auto it1 = lines.begin();
    auto it2 = other.lines.begin();
    while (it1 != lines.end() && it2 != other.lines.end()) {
      if (*it1 == *it2)
        return true;
      else if (*it1 < *it2)
        ++it1;
      else
        ++it2;
    }
    return false;
  }
};