// Draws broken and touching digits, and checks that repair joins and splits the right ones.
// Instead of the CNN, the judge compares a glyph to clean drawings of digits.
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>
#include <opencv2/imgproc/imgproc.hpp>
#include "cnn/repair.h"

using mathocr::Kind;

static int failures = 0;
static const cv::Scalar INK(30, 60, 140);

static cv::Mat blank() { return cv::Mat(800, 1000, CV_8UC3, cv::Scalar(240, 240, 240)); }
static void line(cv::Mat& p, std::vector<cv::Point> q) {
    for (size_t i = 0; i + 1 < q.size(); i++) cv::line(p, q[i], q[i + 1], INK, 7, cv::LINE_AA);
}
static void zero(cv::Mat& p, int x, int y) { cv::ellipse(p, cv::Point(x, y), cv::Size(18, 30), 0, 0, 360, INK, 7, cv::LINE_AA); }
static void one(cv::Mat& p, int x, int y) { line(p, {{x, y - 30}, {x, y + 30}}); }
static void three(cv::Mat& p, int x, int y, int gap = 0, int r = 16) {  // two arcs, `gap` apart
    cv::ellipse(p, cv::Point(x, y - r - gap), cv::Size(18 * r / 16, r), 0, -150, 90, INK, 7, cv::LINE_AA);
    cv::ellipse(p, cv::Point(x, y + r), cv::Size(18 * r / 16, r), 0, -90, 150, INK, 7, cv::LINE_AA);
}
static void four(cv::Mat& p, int x, int y, int gap = 0) {  // a "u", and a tail `gap` to the right
    line(p, {{x - 18, y - 30}, {x - 18, y}, {x + 12, y}});
    line(p, {{x + 12 + gap, y - 30}, {x + 12 + gap, y + 30}});
}

static double likeness(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
    double ab = 0, aa = 1, bb = 1;
    for (size_t i = 0; i < a.size(); i++) ab += a[i] * b[i], aa += a[i] * a[i], bb += b[i] * b[i];
    return ab / std::sqrt(aa * bb);
}

struct Known { char digit; std::vector<uint8_t> image; };
static std::vector<Known> known;

static void learn(char digit, const std::function<void(cv::Mat&)>& draw) {
    cv::Mat page = blank();
    draw(page);
    for (int i = 0; i < 3; i++) zero(page, 700 + i * 60, 600);  // so that the digit height is known
    for (auto& s : mathocr::findSymbols(page.data, page.cols, page.rows, int(page.step)))
        if (s.kind == Kind::Glyph && s.box.y < 500) known.push_back({digit, s.image});
}

static mathocr::Scores judge(const std::vector<uint8_t>& image) {
    mathocr::Scores out{};
    for (const Known& k : known) {
        float& score = out[k.digit - '0'];
        score = std::max(score, float(std::min(1.0, std::max(0.0, (likeness(image, k.image) - .4) * 2))));
    }
    return out;
}

// want: the digits from left to right, then top to bottom; "-" for a bar, "." for a dot.
static void check(const char* name, const std::string& want, const std::function<void(cv::Mat&)>& draw) {
    cv::Mat photo = blank();
    draw(photo);
    for (int i = 0; i < 3; i++) zero(photo, 700 + i * 60, 600);
    mathocr::Page page(photo);
    auto got = mathocr::repair(page, judge);
    std::sort(got.begin(), got.end(), [](auto& a, auto& b) { return a.piece.box.x + a.piece.box.y * .01 < b.piece.box.x + b.piece.box.y * .01; });
    std::string text;
    for (auto& n : got) {
        if (n.piece.box.y > 500 * page.clean.scale) continue;
        if (n.piece.kind == Kind::Bar) text += '-';
        else if (n.piece.kind != Kind::Glyph) text += '.';
        else text += mathocr::kClasses[std::max_element(n.scores.begin(), n.scores.end()) - n.scores.begin()];
    }
    if (text == want) return;
    failures++;
    printf("FAILED: %s: want %s, got %s\n", name, want.c_str(), text.c_str());
}

int main() {
    learn('0', [](cv::Mat& p) { zero(p, 200, 200); });
    learn('1', [](cv::Mat& p) { one(p, 200, 200); });
    learn('3', [](cv::Mat& p) { three(p, 200, 200); });
    learn('4', [](cv::Mat& p) { four(p, 200, 200); });
    learn('4', [](cv::Mat& p) { four(p, 200, 200, 10), line(p, {{212, 200}, {222, 200}}); });  // a wider one
    if (known.size() != 5) {
        printf("FAILED: the judge doesn't know its digits\n");
        return 1;
    }
    check("whole digits", "0134", [](cv::Mat& p) { zero(p, 200, 200), one(p, 270, 200), three(p, 330, 200), four(p, 400, 200); });
    check("a broken 3", "3", [](cv::Mat& p) { three(p, 200, 200, 13, 24); });
    check("a 4 without its tail", "4", [](cv::Mat& p) { four(p, 200, 200, 10); });
    check("stacked digits", "33", [](cv::Mat& p) { three(p, 200, 200), three(p, 200, 280); });
    check("close neighbors", "11", [](cv::Mat& p) { one(p, 200, 200), one(p, 215, 200); });
    check("touching digits", "00", [](cv::Mat& p) { zero(p, 200, 200), zero(p, 237, 200); });
    check("a wide 4", "4", [](cv::Mat& p) { four(p, 200, 200, 2); });
    check("fraction", "-34", [](cv::Mat& p) { three(p, 200, 172), line(p, {{165, 222}, {235, 222}}), four(p, 205, 276); });
    check("multiply dot", "0.0", [](cv::Mat& p) { zero(p, 200, 200), cv::circle(p, cv::Point(237, 200), 5, INK, -1, cv::LINE_AA), zero(p, 275, 200); });
    printf(failures ? "%d failed\n" : "all passed\n", failures);
    return failures != 0;
}
