#pragma once
#include "LiveRange.h"
#include <set>
#include <string>
#include <vector>

/**
 * @brief Represents a Web, the union of overlapping LiveRanges for one
 * variable.
 *
 * A web is the fundamental unit of register allocation. Each web becomes
 * a node in the interference graph and is assigned either a register (r0..rN-1)
 * or memory (M).
 *
 * Webs are constructed by greedily merging LiveRanges that share at least one
 * program point, or where one's use-line equals another's def-line (e.g.
 * i=i+1).
 *
 * Time complexity notes:
 *  - mergeFrom: O(n log n) for set union
 *  - interferesWidth: O(n + m) for set intersection check
 */
class Web {
public:
  int id;              ///< Unique numeric ID (used as graph node key)
  std::string varName; ///< Name of the source variable (e.g. "i", "sum")
  std::set<int> lines; ///< Union of all program points across merged LiveRanges
  int defLine = -1; ///< The definition point (+) of the earliest merged range
  int useLine = -1; ///< The last use point (-) of the merged range
  std::string assignment; ///< Result of allocation: "r0", "r1", ... or "M"

  /**
   * @brief Constructs a Web from a single LiveRange.
   * @param id   Unique identifier for this web.
   * @param name Variable name this web belongs to.
   * @param lr   The initial LiveRange to seed this web.
   */
  Web(int id, const std::string &name, const LiveRange &lr)
      : id(id), varName(name), lines(lr.lines), defLine(lr.defLine),
        useLine(lr.useLine), assignment("M") {}

  /**
   * @brief Merges another LiveRange into this web.
   *
   * Updates the set of lines (union), and updates defLine / useLine
   * if the new range extends either boundary.
   *
   * @param lr The LiveRange to absorb.
   *
   * Time complexity: O(n log n)
   */
  void mergeFrom(const LiveRange &lr) {
    for (int l : lr.lines)
      lines.insert(l);
    if (lr.defLine != -1 && (defLine == -1 || lr.defLine < defLine))
      defLine = lr.defLine;
    if (lr.useLine != -1 && (useLine == -1 || lr.useLine > useLine))
      useLine = lr.useLine;
  }

  /**
   * @brief Checks whether this web interferes with another.
   *
   * Two webs interfere if they are simultaneously live at any program point.
   * Exception: if web A's useLine == web B's defLine (or vice versa), and the
   * overlap is only at that single point, they do NOT interfere, because the
   * old value was consumed before the new one was produced.
   *
   * @param other The other Web to compare.
   * @return true if the two webs interfere and cannot share a register.
   *
   * Time complexity: O(n + m)
   */
  bool interferesWidth(const Web &other) const {
    // Find shared program points
    std::vector<int> shared;
    auto it1 = lines.begin();
    auto it2 = other.lines.begin();
    while (it1 != lines.end() && it2 != other.lines.end()) {
      if (*it1 == *it2) {
        shared.push_back(*it1);
        ++it1;
        ++it2;
      } else if (*it1 < *it2)
        ++it1;
      else
        ++it2;
    }

    if (shared.empty())
      return false;

    // Special case: only shared point is where one ends (-) and the other
    // begins (+) In that case, they do NOT interfere.
    if (shared.size() == 1) {
      int pt = shared[0];
      bool aEndsHere = (useLine == pt);
      bool bStartsHere = (other.defLine == pt);
      if (aEndsHere && bStartsHere)
        return false;

      bool bEndsHere = (other.useLine == pt);
      bool aStartsHere = (defLine == pt);
      if (bEndsHere && aStartsHere)
        return false;
    }

    return true;
  }

  /**
   * @brief Checks whether a LiveRange should be merged into this web.
   *
   * Merging occurs if the ranges share a line, OR if one's use-line equals
   * the other's def-line (the i=i+1 case described in the spec).
   *
   * @param lr The LiveRange to check.
   * @return true if the LiveRange should be merged into this web.
   */
  bool shouldMerge(const LiveRange &lr) const {
    // Direct overlap
    LiveRange self;
    self.lines = lines;
    if (self.intersects(lr))
      return true;

    // Touching: this web's use-line == lr's def-line (or vice versa)
    if (useLine != -1 && lr.defLine != -1 && useLine == lr.defLine)
      return true;
    if (defLine != -1 && lr.useLine != -1 && defLine == lr.useLine)
      return true;

    return false;
  }

  std::set<int>::const_iterator longest_dead_interval(int &maxInterval) const {
    maxInterval = 0;

    if (lines.size() < 2) {
      return lines.end();
    }

    auto bestIt = lines.end();
    auto it = lines.begin();
    auto nextIt = std::next(it);

    while (nextIt != lines.end()) {
      int curInterval = *nextIt - *it;
      if (curInterval > maxInterval) {
        maxInterval = curInterval;
        bestIt = it;
      }
      ++it;
      ++nextIt;
    }
    return bestIt;
  }
};
