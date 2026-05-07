#pragma once
#include <set>
#include <string>

/**
 * @brief Represents a single live range entry from the input file.
 *
 * A live range is one contiguous interval during which a variable holds
 * a value that may be used in the future. It corresponds to one line
 * of the input file, e.g.:  i: 9+, 10, 11, 12-
 *
 * A variable may have multiple live ranges. These are later merged into
 * Webs when they overlap.
 *
 * Time complexity notes:
 *  - Construction: O(n log n) where n = number of program points
 *  - Overlap check (intersects): O(n + m) using set iteration
 */
struct LiveRange {
    std::set<int> lines;   ///< All program points (line numbers) in this range
    int defLine  = -1;     ///< Line where variable is defined (+), or -1 if absent
    int useLine  = -1;     ///< Line where variable is last used (-), or -1 if absent

    /**
     * @brief Checks whether this live range shares any program point with another.
     *
     * Two live ranges "touch" if they share at least one line number.
     * Used to decide whether to merge them into the same Web.
     *
     * Special case from the spec: if this range's useLine == other's defLine,
     * they should still be merged (e.g., i = i + 1 — use and def on same line).
     * That case is handled at the Web-building level, not here.
     *
     * @param other The other LiveRange to compare against.
     * @return true if the two ranges share at least one program point.
     *
     * Time complexity: O(n + m) where n, m are the sizes of the two sets.
     */
    bool intersects(const LiveRange& other) const {
        auto it1 = lines.begin();
        auto it2 = other.lines.begin();
        while (it1 != lines.end() && it2 != other.lines.end()) {
            if (*it1 == *it2) return true;
            else if (*it1 < *it2) ++it1;
            else ++it2;
        }
        return false;
    }
};
