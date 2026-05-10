#pragma once
#include <map>
#include <string>
#include <vector>
#include "LiveRange.h"
#include "Web.h"

/**
 * @brief Configuration read from the registers/algorithm input file.
 */
struct Config
{
    int numRegisters = 0; ///< Number of available physical registers (N)
    std::string algorithm =
        "basic";            ///< "basic", "spilling", "splitting", or "free"
    int algorithmParam = 0; ///< K parameter for spilling/splitting (0 if unused)
    std::string outputFile; ///< Path to write output (batch mode only)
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