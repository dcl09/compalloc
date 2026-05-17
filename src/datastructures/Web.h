#pragma once
#include "LiveRange.h"
#include <set>
#include <string>
#include <vector>

class Web {
public:
  int id;
  std::string varName;
  std::set<int> lines;
  std::set<int> defs;
  std::set<int> uses;
  std::string assignment;

  Web(int id, const std::string &name, const LiveRange &lr)
      : id(id), varName(name), lines(lr.lines), defs(lr.defs), uses(lr.uses),
        assignment("M") {}

  void mergeFrom(const LiveRange &lr) {
    lines.insert(lr.lines.begin(), lr.lines.end());
    defs.insert(lr.defs.begin(), lr.defs.end());
    uses.insert(lr.uses.begin(), lr.uses.end());
  }

  bool interferesWidth(const Web &other) const {
    std::vector<int> shared;
    auto it1 = lines.begin();
    auto it2 = other.lines.begin();
    while (it1 != lines.end() && it2 != other.lines.end()) {
      if (*it1 == *it2) {
        shared.push_back(*it1);
        ++it1;
        ++it2;
      } else if (*it1 < *it2) {
        ++it1;
      } else {
        ++it2;
      }
    }

    if (shared.empty())
      return false;

    for (int pt : shared) {
      bool aEnds = uses.count(pt);
      bool bStarts = other.defs.count(pt);
      bool bEnds = other.uses.count(pt);
      bool aStarts = defs.count(pt);

      bool isTransition = (aEnds && bStarts) || (bEnds && aStarts);

      if (!isTransition) {
        return true;
      }
    }
    return false;
  }

  bool shouldMerge(const LiveRange &lr) const {
    LiveRange self;
    self.lines = lines;
    if (self.intersects(lr))
      return true;

    for (int u : uses)
      if (lr.defs.count(u))
        return true;
    for (int d : defs)
      if (lr.uses.count(d))
        return true;

    return false;
  }
};