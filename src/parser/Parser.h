#pragma once
#include "../datastructures/LiveRange.h"
#include "../datastructures/Web.h"
#include "../datastructures/AllocationData.h"
#include <map>
#include <string>
#include <vector>

/**
 * @brief Parses both input files and builds the AllocationData structure.
 *
 * Parsing is split into two phases:
 *  1. parseRangesFile - reads variable live ranges.
 *  2. parseConfigFile - reads register count and algorithm selection.
 *
 * Web construction (merging live ranges) happens in buildWebs(), which is
 * called automatically by parse().
 */
class Parser
{
public:
  /**
   * @brief Full parse: reads both files and builds webs.
   * @param rangesFile Path to the live ranges file.
   * @param configFile Path to the registers/algorithm config file.
   * @param data       Output: populated AllocationData.
   * @throws std::runtime_error on any file or format error.
   */
  static void parse(const std::string &rangesFile,
                    const std::string &configFile, AllocationData &data);

private:
  /**
   * @brief Parses the live ranges file into data.rawRanges.
   *
   * Format per line:
   *   varName: line1[+], line2, ..., lineN[-]
   * Lines starting with '#' are comments and ignored.
   * A '+' suffix on a line number marks the definition point.
   * A '-' suffix marks the last use point.
   *
   * @param filename Path to the ranges file.
   * @param data     Populated in-place.
   *
   * Time complexity: O(L * P log P) where L = number of lines in file,
   *                  P = program points per range.
   */
  static void parseRangesFile(const std::string &filename,
                              AllocationData &data);

  /**
   * @brief Parses the config file into data.config.
   *
   * Format:
   *   registers: N
   *   algorithm: basic | spilling, K | splitting, K | free
   *
   * @param filename Path to the config file.
   * @param data     Populated in-place.
   */
  static void parseConfigFile(const std::string &filename,
                              AllocationData &data);

  /**
   * @brief Merges raw live ranges into webs and populates data.webs.
   *
   * Algorithm (greedy):
   *   For each variable, for each live range:
   *     Find any existing web for this variable that overlaps with this range.
   *     If found: merge into that web (repeat until no more merges possible).
   *     If not found: create a new web seeded with this range.
   *
   * Time complexity: O(V * R^2 * P) where V = variables, R = ranges per
   * variable, P = program points per range. Acceptable for compiler inputs.
   *
   * @param data AllocationData with rawRanges populated; webs written here.
   */
  static void buildWebs(AllocationData &data);

  // String utilities

  /// Removes leading and trailing whitespace.
  static std::string trim(const std::string &s);

  /// Parses a single token like "12+", "7-", or "8" into line number and flags.
  /// Sets isDef=true if ends with '+', isUse=true if ends with '-'.
  static int parsePoint(const std::string &token, bool &isDef, bool &isUse);
};
