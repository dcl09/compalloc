#pragma once
#include "../dataStructures/LiveRange.h"
#include "../dataStructures/Web.h"
#include <string>
#include <vector>
#include <map>

/**
 * @brief Configuration read from the registers/algorithm input file.
 */
struct Config
{
    int numRegisters = 0;            ///< Number of available physical registers (N)
    std::string algorithm = "basic"; ///< "basic", "spilling", "splitting", or "free"
    int algorithmParam = 0;          ///< K parameter for spilling/splitting (0 if unused)
    std::string outputFile;          ///< Path to write output (batch mode only)
};

/**
 * @brief Central data container holding all parsed and derived structures.
 *
 * After parsing, this holds:
 *  1. Raw live ranges per variable name.
 *  2. Webs derived by merging overlapping live ranges.
 *  3. The algorithm configuration.
 */
struct AllocationData
{
    /// Raw live ranges keyed by variable name.
    /// Each variable may have multiple live ranges before merging.
    std::map<std::string, std::vector<LiveRange>> rawRanges;

    /// Final webs after merging. Indexed by web ID.
    std::vector<Web> webs;

    /// Algorithm configuration.
    Config config;

    /// Whether data has been successfully loaded.
    bool loaded = false;

    std::string rangesFilePath;
    std::string configFilePath;

    bool isLoaded() const { return loaded; }
};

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
                      const std::string &configFile,
                      AllocationData &data);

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
    static void parseRangesFile(const std::string &filename, AllocationData &data);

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
    static void parseConfigFile(const std::string &filename, AllocationData &data);

    /**
     * @brief Merges raw live ranges into webs and populates data.webs.
     *
     * Algorithm (greedy):
     *   For each variable, for each live range:
     *     Find any existing web for this variable that overlaps with this range.
     *     If found: merge into that web (repeat until no more merges possible).
     *     If not found: create a new web seeded with this range.
     *
     * Time complexity: O(V * R^2 * P) where V = variables, R = ranges per variable,
     *                  P = program points per range. Acceptable for compiler inputs.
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
