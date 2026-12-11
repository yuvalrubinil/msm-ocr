#pragma once
#include <opencv2/core/core.hpp>

namespace mathocr {

struct Clean {
    cv::Mat ink;   // 8-bit mask, 255 = ink
    cv::Mat faint;  // 8-bit mask: almost dark enough to be ink
    cv::Mat dark;  // 8-bit, how dark next to the paper: 0 = paper, 255 = black
    int level;     // how dark this page's ink is, on that scale
    double scale;  // ink pixels per photo pixel
};

// Photo (RGB) -> ink mask, without shadows, stains, notebook lines and bleed-through.
Clean cleanUp(const cv::Mat& rgb);

}  // namespace mathocr
