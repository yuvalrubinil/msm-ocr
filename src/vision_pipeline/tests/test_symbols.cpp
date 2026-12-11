// Draws small pages and checks what the symbol finder sees.
#include <cstdio>
#include <functional>
#include <map>
#include <string>
#include <opencv2/imgproc/imgproc.hpp>
#include "mathocr.h"

using Counts = std::map<std::string, int>;

static int failures = 0;

static Counts count(const cv::Mat& page) {
    Counts out;
    for (auto& s : mathocr::findSymbols(page.data, page.cols, page.rows, int(page.step))) out[mathocr::kindName(s.kind)]++;
    return out;
}

static void check(const char* name, const Counts& want, const std::function<void(cv::Mat&)>& draw) {
    cv::Mat page(1600, 1200, CV_8UC3, cv::Scalar(240, 240, 240));
    draw(page);
    Counts got = count(page);
    if (got == want) return;
    failures++;
    printf("FAILED: %s\n", name);
    for (auto& k : want) printf("  want %d %s\n", k.second, k.first.c_str());
    for (auto& k : got) printf("  got  %d %s\n", k.second, k.first.c_str());
}

static const cv::Scalar INK(30, 60, 140);

static void stroke(cv::Mat& p, int x0, int y0, int x1, int y1, int width = 7) {
    cv::line(p, cv::Point(x0, y0), cv::Point(x1, y1), INK, width, cv::LINE_AA);
}
static void dot(cv::Mat& p, int x, int y) { cv::circle(p, cv::Point(x, y), 6, INK, -1, cv::LINE_AA); }
static void zero(cv::Mat& p, int x, int y) { cv::ellipse(p, cv::Point(x, y), cv::Size(18, 30), 0, 0, 360, INK, 7, cv::LINE_AA); }
static void digits(cv::Mat& p) {  // three zeros, so that the digit height is known
    for (int i = 0; i < 3; i++) zero(p, 200 + i * 60, 300);
}

int main() {
    check("blank page", {}, [](cv::Mat&) {});
    check("digits", {{"glyph", 3}}, digits);
    check("minus", {{"glyph", 3}, {"bar", 1}}, [](cv::Mat& p) { digits(p), stroke(p, 400, 300, 430, 300); });
    auto pale = [](cv::Mat& p, int x0, int y0, int x1) { cv::line(p, cv::Point(x0, y0), cv::Point(x1, y0), cv::Scalar(116, 130, 175), 7, cv::LINE_AA); };
    check("faint minus", {{"glyph", 4}, {"bar", 1}}, [&](cv::Mat& p) { digits(p), zero(p, 480, 300), pale(p, 405, 300, 435); });
    check("faint mark far from any digit", {{"glyph", 3}}, [&](cv::Mat& p) { digits(p), pale(p, 700, 900, 730); });
    check("faint long line", {{"glyph", 3}}, [&](cv::Mat& p) { digits(p), pale(p, 20, 300, 140); });
    check("equals", {{"glyph", 3}, {"equals", 1}}, [](cv::Mat& p) { digits(p), stroke(p, 400, 290, 435, 290), stroke(p, 400, 312, 435, 312); });
    check("divide", {{"glyph", 3}, {"divide", 1}}, [](cv::Mat& p) { digits(p), stroke(p, 400, 300, 440, 300), dot(p, 420, 280), dot(p, 420, 320); });
    check("colon", {{"glyph", 3}, {"colon", 1}}, [](cv::Mat& p) { digits(p), dot(p, 400, 288), dot(p, 400, 318); });
    check("multiply dot", {{"glyph", 3}, {"dot", 1}}, [](cv::Mat& p) { digits(p), dot(p, 400, 300); });
    check("fraction", {{"glyph", 2}, {"bar", 1}}, [](cv::Mat& p) { zero(p, 300, 300), stroke(p, 270, 355, 330, 355), zero(p, 300, 410); });
    check("question mark", {{"glyph", 4}}, [](cv::Mat& p) {
        digits(p);
        cv::ellipse(p, cv::Point(420, 285), cv::Size(16, 16), 0, 180, 450, INK, 7, cv::LINE_AA);
        stroke(p, 420, 301, 420, 315), dot(p, 420, 338);
    });
    check("vertical exercise", {{"glyph", 6}, {"bar", 1}}, [](cv::Mat& p) {
        digits(p);
        for (int i = 0; i < 3; i++) zero(p, 200 + i * 60, 390);
        stroke(p, 150, 440, 350, 448);
    });
    check("digits touching the line", {{"glyph", 6}, {"bar", 1}}, [](cv::Mat& p) {
        digits(p), stroke(p, 150, 336, 350, 336);
        for (int i = 0; i < 3; i++) zero(p, 700 + i * 60, 600);
    });
    check("squared paper", {{"glyph", 3}, {"bar", 1}}, [](cv::Mat& p) {
        for (int i = 50; i < 1600; i += 50) {
            cv::line(p, cv::Point(0, i), cv::Point(1200, i), cv::Scalar(165, 195, 215), 2);
            cv::line(p, cv::Point(i, 0), cv::Point(i, 1600), cv::Scalar(165, 195, 215), 2);
        }
        digits(p), stroke(p, 150, 360, 350, 360);
    });
    check("shadow across the digits", {{"glyph", 3}, {"bar", 1}}, [](cv::Mat& p) {
        digits(p), stroke(p, 150, 360, 350, 360);
        cv::Mat half = p(cv::Rect(0, 0, 260, 1600));
        half.convertTo(half, -1, .45);
    });
    check("blank answer", {{"glyph", 3}, {"equals", 1}, {"bar", 1}}, [](cv::Mat& p) {
        digits(p), stroke(p, 400, 290, 435, 290), stroke(p, 400, 312, 435, 312), stroke(p, 470, 330, 650, 330);
    });
    printf(failures ? "%d failed\n" : "all passed\n", failures);
    return failures != 0;
}
