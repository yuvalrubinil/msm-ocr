#include "cv/clean.h"
#include <algorithm>
#include <vector>
#include <opencv2/imgproc/imgproc.hpp>

namespace mathocr {

namespace {

const int kLongSide = 1600;  // every photo is resized to this
const int kStroke = 31;      // wider than any pen stroke

// How dark each pixel is next to the paper around it: 0 = paper, 255 = black.
cv::Mat darkness(const cv::Mat& gray) {
    // Closing erases everything thinner than kStroke. What's left is paper, shadows included.
    cv::Mat smooth, paper;
    cv::GaussianBlur(gray, smooth, cv::Size(3, 3), 0);
    cv::Mat k = cv::getStructuringElement(cv::MORPH_RECT, cv::Size(kStroke, kStroke));
    cv::morphologyEx(smooth, paper, cv::MORPH_CLOSE, k);
    cv::blur(paper, paper, cv::Size(9, 9));
    cv::Mat out(gray.size(), CV_8U);
    for (int y = 0; y < gray.rows; y++) {
        const uchar *s = smooth.ptr(y), *p = paper.ptr(y);
        uchar* o = out.ptr(y);
        for (int x = 0; x < gray.cols; x++)
            o[x] = s[x] >= p[x] ? 0 : uchar(255 - 255 * s[x] / p[x]);
    }
    return out;
}

// How dark this page's ink is. Otsu's method finds the threshold that best separates pale marks, such as
// notebook lines, from ink; the answer is the median of what's above it.
int inkLevel(const cv::Mat& dark) {
    const int kPaper = 45;  // paler than this is never ink
    double hist[256] = {0}, total = 0, sum = 0;
    for (int y = 0; y < dark.rows; y++)
        for (int x = 0; x < dark.cols; x++)
            hist[dark.at<uchar>(y, x)]++;
    for (int i = kPaper; i < 256; i++) total += hist[i], sum += i * hist[i];
    int threshold = kPaper;
    double pale = 0, paleSum = 0, best = -1;
    for (int i = kPaper; i < 255; i++) {
        pale += hist[i], paleSum += i * hist[i];
        double ink = total - pale;
        if (pale == 0 || ink == 0) continue;
        double gap = paleSum / pale - (sum - paleSum) / ink, score = pale * ink * gap * gap;
        if (score > best) best = score, threshold = i;
    }
    double above = 0, seen = 0;
    for (int i = threshold + 1; i < 256; i++) above += hist[i];
    int level = threshold + 1;
    while (level < 255 && (seen += hist[level]) < above / 2) level++;
    return level;
}

// How dark the text is. A logo or a frame can be far darker than the text, and most of a page's dark pixels.
// Text is thin strokes of moderate size: take the median of how dark each such piece gets. 0 if there are too few.
int textLevel(const cv::Mat& dark, int inkLevel) {
    cv::Mat mask = dark > std::max(45, inkLevel * 3 / 10), labels, stats, centers;
    int n = cv::connectedComponentsWithStats(mask, labels, stats, centers, 8, CV_32S);
    std::vector<int> top(n, 0), tops;
    for (int y = 0; y < dark.rows; y++)
        for (int x = 0; x < dark.cols; x++) {
            int& t = top[labels.at<int>(y, x)];
            t = std::max(t, int(dark.at<uchar>(y, x)));
        }
    for (int i = 1; i < n; i++) {
        const int* s = stats.ptr<int>(i);
        int w = s[cv::CC_STAT_WIDTH], h = s[cv::CC_STAT_HEIGHT];
        // Solid rectangles are dashes, of a frame for example.
        bool text = h >= 12 && h < 160 && w >= 4 && w < 160 && s[cv::CC_STAT_AREA] < w * h * .75 && top[i] > inkLevel / 2;
        if (text) tops.push_back(top[i]);
    }
    if (tops.size() < 20) return 0;
    std::nth_element(tops.begin(), tops.begin() + tops.size() / 2, tops.end());
    return tops[tops.size() / 2];
}

}  // namespace

Clean cleanUp(const cv::Mat& rgb) {
    Clean out;
    out.scale = double(kLongSide) / std::max(rgb.cols, rgb.rows);
    cv::Mat img;
    cv::resize(rgb, img, cv::Size(), out.scale, out.scale, out.scale < 1 ? cv::INTER_AREA : cv::INTER_CUBIC);

    // Blue, black, pencil and red ink are all dark in red or green. Brown stains are mostly dark in blue.
    cv::Mat red, green;
    cv::extractChannel(img, red, 0);
    cv::extractChannel(img, green, 1);
    cv::Mat dark = cv::max(darkness(red), darkness(green));

    // Ink is whatever is dark enough and touches something really dark.
    // Notebook lines, creases and bleed-through are too pale.
    int level = inkLevel(dark);
    if (int text = textLevel(dark, level)) level = std::min(level, text);
    cv::Mat weak = dark > std::max(45, int(level * .4)), labels;
    int n = cv::connectedComponents(weak, labels, 8, CV_32S);
    std::vector<int> strong(n, 0), fair(n, 0);
    for (int y = 0; y < dark.rows; y++)
        for (int x = 0; x < dark.cols; x++) {
            strong[labels.at<int>(y, x)] += dark.at<uchar>(y, x) > level * .65;
            fair[labels.at<int>(y, x)] += dark.at<uchar>(y, x) > level * .45;
        }
    strong[0] = fair[0] = 0;
    out.faint.create(dark.size(), CV_8U);
    out.ink.create(dark.size(), CV_8U);
    for (int y = 0; y < dark.rows; y++)
        for (int x = 0; x < dark.cols; x++) {
            int i = labels.at<int>(y, x);
            out.ink.at<uchar>(y, x) = strong[i] >= 4 ? 255 : 0;
            out.faint.at<uchar>(y, x) = strong[i] < 4 && fair[i] >= 4 ? 255 : 0;
        }
    out.dark = dark;
    out.level = level;
    return out;
}

}  // namespace mathocr
