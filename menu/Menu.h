#pragma once
#include "../parser/Parser.h"
#include <string>

/**
 * @brief Interactive command-line menu for the Register Allocation Tool.
 *
 * Provides a box-drawing UI identical in aesthetic to the previous project.
 * Handles both interactive mode (this class) and batch mode (main.cpp).
 */
class Menu
{
public:
    explicit Menu(AllocationData &data);

    /// Starts the interactive menu loop.
    void run();

private:
    static constexpr int W = 56; ///< Inner box width (characters)

    AllocationData &data;

    // ── Box drawing helpers ──
    void boxTop() const;
    void boxBot() const;
    void boxSep() const;
    void boxDiv() const;
    void boxRow(const std::string &t) const;
    void boxCenter(const std::string &t) const;
    void boxBlank() const;

    // ── Display helpers ──
    static std::string algDesc(const std::string &alg, int param);

    // ── Menu handlers ──
    int getChoice();
    void pause();

    void doLoad();             ///< [1] Load ranges + config files
    void doShowWebs();         ///< [2] Show parsed webs
    void doShowInterference(); ///< [3] Show interference graph
    void doShowConfig();       ///< [4] Show configuration
    void doRunAllocator();     ///< [5] Run selected algorithm
};
