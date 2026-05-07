#include "Parser.h"
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <algorithm>
#include <cctype>

//  String utilities

std::string Parser::trim(const std::string &s)
{
    size_t a = s.find_first_not_of(" \t\r\n");
    size_t b = s.find_last_not_of(" \t\r\n");
    return (a == std::string::npos) ? "" : s.substr(a, b - a + 1);
}

int Parser::parsePoint(const std::string &raw, bool &isDef, bool &isUse)
{
    isDef = false;
    isUse = false;
    std::string t = trim(raw);
    if (t.empty())
        throw std::runtime_error("Empty program point token");

    char last = t.back();
    if (last == '+')
    {
        isDef = true;
        t.pop_back();
    }
    else if (last == '-')
    {
        isUse = true;
        t.pop_back();
    }

    t = trim(t);
    if (t.empty())
        throw std::runtime_error("Program point token has no number");

    try
    {
        size_t pos;
        int val = std::stoi(t, &pos);
        if (pos != t.size())
            throw std::runtime_error("Unexpected characters in program point: " + raw);
        return val;
    }
    catch (const std::invalid_argument &)
    {
        throw std::runtime_error("Invalid program point number: " + raw);
    }
}

//  parseRangesFile

void Parser::parseRangesFile(const std::string &filename, AllocationData &data)
{
    std::ifstream fin(filename);
    if (!fin.is_open())
        throw std::runtime_error("Cannot open ranges file: " + filename);

    std::vector<std::string> errors;
    std::string line;
    int ln = 0;

    while (std::getline(fin, line))
    {
        ++ln;
        std::string t = trim(line);
        if (t.empty() || t[0] == '#')
            continue; // skip blanks and comments

        // Expect format: "varName: p1, p2, ..."
        size_t colonPos = t.find(':');
        if (colonPos == std::string::npos)
        {
            errors.push_back("Line " + std::to_string(ln) + ": Missing ':' separator");
            continue;
        }

        std::string varName = trim(t.substr(0, colonPos));
        std::string rest = trim(t.substr(colonPos + 1));

        if (varName.empty())
        {
            errors.push_back("Line " + std::to_string(ln) + ": Empty variable name");
            continue;
        }
        if (rest.empty())
        {
            errors.push_back("Line " + std::to_string(ln) + ": No program points for '" + varName + "'");
            continue;
        }

        // Parse the comma-separated program points
        LiveRange lr;
        bool hasDef = false, hasUse = false;

        std::istringstream iss(rest);
        std::string token;
        bool ok = true;

        while (std::getline(iss, token, ','))
        {
            token = trim(token);
            if (token.empty())
                continue;

            bool isDef, isUse;
            int lineNum;
            try
            {
                lineNum = parsePoint(token, isDef, isUse);
            }
            catch (const std::runtime_error &e)
            {
                errors.push_back("Line " + std::to_string(ln) + ": " + e.what());
                ok = false;
                break;
            }

            if (lineNum <= 0)
            {
                errors.push_back("Line " + std::to_string(ln) +
                                 ": Program point must be positive, got " + std::to_string(lineNum));
                ok = false;
                break;
            }

            lr.lines.insert(lineNum);

            if (isDef)
            {
                if (hasDef)
                {
                    errors.push_back("Line " + std::to_string(ln) +
                                     ": Multiple '+' definitions in one live range for '" + varName + "'");
                }
                lr.defLine = lineNum;
                hasDef = true;
            }
            if (isUse)
            {
                if (hasUse)
                {
                    errors.push_back("Line " + std::to_string(ln) +
                                     ": Multiple '-' uses in one live range for '" + varName + "'");
                }
                lr.useLine = lineNum;
                hasUse = true;
            }
        }

        if (!ok)
            continue;
        if (lr.lines.empty())
        {
            errors.push_back("Line " + std::to_string(ln) +
                             ": Live range for '" + varName + "' has no valid program points");
            continue;
        }

        data.rawRanges[varName].push_back(lr);
    }

    if (!errors.empty())
    {
        std::ostringstream oss;
        oss << "Errors in ranges file '" << filename << "' — "
            << errors.size() << " issue(s):\n";
        for (size_t i = 0; i < errors.size(); ++i)
            oss << "  [" << (i + 1) << "] " << errors[i] << "\n";
        throw std::runtime_error(oss.str());
    }

    if (data.rawRanges.empty())
        throw std::runtime_error("No valid variable ranges found in: " + filename);
}

//  parseConfigFile

void Parser::parseConfigFile(const std::string &filename, AllocationData &data)
{
    std::ifstream fin(filename);
    if (!fin.is_open())
        throw std::runtime_error("Cannot open config file: " + filename);

    std::vector<std::string> errors;
    bool sawRegisters = false, sawAlgorithm = false;
    std::string line;
    int ln = 0;

    while (std::getline(fin, line))
    {
        ++ln;
        std::string t = trim(line);
        if (t.empty() || t[0] == '#')
            continue;

        size_t colonPos = t.find(':');
        if (colonPos == std::string::npos)
        {
            errors.push_back("Line " + std::to_string(ln) + ": Missing ':' separator");
            continue;
        }

        std::string key = trim(t.substr(0, colonPos));
        std::string val = trim(t.substr(colonPos + 1));

        if (key == "registers")
        {
            try
            {
                size_t pos;
                int n = std::stoi(val, &pos);
                if (pos != val.size())
                    throw std::invalid_argument("");
                if (n < 1)
                    throw std::range_error("");
                data.config.numRegisters = n;
                sawRegisters = true;
            }
            catch (...)
            {
                errors.push_back("Line " + std::to_string(ln) +
                                 ": 'registers' must be a positive integer, got '" + val + "'");
            }
        }
        else if (key == "algorithm")
        {
            // May be "basic", "free", "spilling, K", or "splitting, K"
            size_t commaPos = val.find(',');
            std::string algName = trim((commaPos == std::string::npos)
                                           ? val
                                           : val.substr(0, commaPos));

            // Normalise to lowercase
            std::transform(algName.begin(), algName.end(), algName.begin(), ::tolower);

            if (algName != "basic" && algName != "spilling" &&
                algName != "splitting" && algName != "free")
            {
                errors.push_back("Line " + std::to_string(ln) +
                                 ": Unknown algorithm '" + algName +
                                 "'. Expected: basic, spilling, splitting, free");
                continue;
            }

            data.config.algorithm = algName;
            sawAlgorithm = true;

            if (commaPos != std::string::npos)
            {
                std::string paramStr = trim(val.substr(commaPos + 1));
                try
                {
                    size_t pos;
                    int k = std::stoi(paramStr, &pos);
                    if (pos != paramStr.size())
                        throw std::invalid_argument("");
                    if (k < 1)
                        throw std::range_error("");
                    data.config.algorithmParam = k;
                }
                catch (...)
                {
                    errors.push_back("Line " + std::to_string(ln) +
                                     ": Algorithm parameter must be a positive integer, got '" + paramStr + "'");
                }
            }
            else if (algName == "spilling" || algName == "splitting")
            {
                errors.push_back("Line " + std::to_string(ln) +
                                 ": Algorithm '" + algName + "' requires a numeric parameter (e.g., '" +
                                 algName + ", 2')");
            }
        }
        else if (key == "output")
        {
            data.config.outputFile = val;
        }
        else
        {
            errors.push_back("Line " + std::to_string(ln) +
                             ": Unknown key '" + key + "'");
        }
    }

    if (!sawRegisters)
        errors.emplace_back("Missing required key: 'registers'");
    if (!sawAlgorithm)
        errors.emplace_back("Missing required key: 'algorithm'");

    if (!errors.empty())
    {
        std::ostringstream oss;
        oss << "Errors in config file '" << filename << "' — "
            << errors.size() << " issue(s):\n";
        for (size_t i = 0; i < errors.size(); ++i)
            oss << "  [" << (i + 1) << "] " << errors[i] << "\n";
        throw std::runtime_error(oss.str());
    }
}

//  buildWebs  —  greedy merge of live ranges

void Parser::buildWebs(AllocationData &data)
{
    int nextId = 0;

    for (auto &[varName, ranges] : data.rawRanges)
    {
        // Each variable starts with no webs; we'll build them here
        std::vector<Web> varWebs;

        for (const LiveRange &lr : ranges)
        {
            // Find all existing webs for this variable that touch this range
            std::vector<int> mergeTargets;
            for (int i = 0; i < (int)varWebs.size(); ++i)
            {
                if (varWebs[i].shouldMerge(lr))
                    mergeTargets.push_back(i);
            }

            if (mergeTargets.empty())
            {
                // No overlap — create a new web seeded with this range
                varWebs.emplace_back(nextId++, varName, lr);
            }
            else
            {
                // Merge into the first matching web
                int base = mergeTargets[0];
                varWebs[base].mergeFrom(lr);

                // If multiple webs now need to be unified (transitive merge),
                // fold them all into 'base' (in reverse order to keep indices valid)
                for (int i = (int)mergeTargets.size() - 1; i >= 1; --i)
                {
                    int idx = mergeTargets[i];
                    // Merge all lines of this secondary web into base
                    for (int l : varWebs[idx].lines)
                        varWebs[base].lines.insert(l);
                    if (varWebs[idx].defLine != -1 &&
                        (varWebs[base].defLine == -1 ||
                         varWebs[idx].defLine < varWebs[base].defLine))
                        varWebs[base].defLine = varWebs[idx].defLine;
                    if (varWebs[idx].useLine != -1 &&
                        (varWebs[base].useLine == -1 ||
                         varWebs[idx].useLine > varWebs[base].useLine))
                        varWebs[base].useLine = varWebs[idx].useLine;
                    varWebs.erase(varWebs.begin() + idx);
                }

                // Re-check: after the merge, this web might now touch others
                // (transitive closure). Simple fix: restart the loop for this var.
                // For compiler-sized inputs this is fine.
                bool changed = true;
                while (changed)
                {
                    changed = false;
                    for (int i = (int)varWebs.size() - 1; i >= 1; --i)
                    {
                        for (int j = 0; j < i; ++j)
                        {
                            // Check if web i and web j should be merged
                            LiveRange rI;
                            rI.lines = varWebs[i].lines;
                            rI.defLine = varWebs[i].defLine;
                            rI.useLine = varWebs[i].useLine;
                            if (varWebs[j].shouldMerge(rI))
                            {
                                for (int l : varWebs[i].lines)
                                    varWebs[j].lines.insert(l);
                                if (varWebs[i].defLine != -1 &&
                                    (varWebs[j].defLine == -1 ||
                                     varWebs[i].defLine < varWebs[j].defLine))
                                    varWebs[j].defLine = varWebs[i].defLine;
                                if (varWebs[i].useLine != -1 &&
                                    (varWebs[j].useLine == -1 ||
                                     varWebs[i].useLine > varWebs[j].useLine))
                                    varWebs[j].useLine = varWebs[i].useLine;
                                varWebs.erase(varWebs.begin() + i);
                                changed = true;
                                break;
                            }
                        }
                        if (changed)
                            break;
                    }
                }
            }
        }

        // Append this variable's webs to the global list
        for (Web &w : varWebs)
            data.webs.push_back(std::move(w));
    }

    // Re-assign IDs sequentially after all merging is done
    for (int i = 0; i < (int)data.webs.size(); ++i)
        data.webs[i].id = i;
}

//  Public entry point

void Parser::parse(const std::string &rangesFile,
                   const std::string &configFile,
                   AllocationData &data)
{
    data = AllocationData{};
    data.rangesFilePath = rangesFile;
    data.configFilePath = configFile;

    parseRangesFile(rangesFile, data);
    parseConfigFile(configFile, data);
    buildWebs(data);

    data.loaded = true;
}
