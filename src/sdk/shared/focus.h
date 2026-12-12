#pragma once
#include <mutex>
#include <optional>
#include <string>
#include <vector>
#include "mathocr.h"

namespace mathocr {

struct Target {
    std::string latex;
    double x, y, w, h;  // 0 to 1, across and down the picture
    bool guessed = false;  // maybe an exercise: only taken where the user taps
};

// Which exercise is the camera pointed at? The one that was tapped, wherever it moves, or else the one in the middle.
// A tap takes the exercise under the finger, and then never swaps it for a neighbor.
// Pictures differ: one may misread a digit, or miss the exercise. So it settles on what most of the last few say.
// look() and tap() may be called from different threads.
class Focus {
public:
    std::optional<Target> look(const std::vector<Exercise>& exercises, int width, int height);
    std::optional<Target> tap(double x, double y);  // 0 to 1
    bool tapped() const;                            // is it following a tapped exercise?

private:
    std::optional<Target> pick();
    std::optional<Target> settle(const std::optional<Target>& seen);

    mutable std::mutex mutex;
    std::vector<Target> page;  // everything in the last picture
    double aspect = 1;         // its height, next to its width
    bool aimed = false, found = false;
    double aimX = 0, aimY = 0;  // the tap
    Target held;                // the tapped exercise, where it was last seen
    int misses = 0;
    std::vector<std::optional<Target>> last;  // newest first
    std::string shown;
};

}  // namespace mathocr
