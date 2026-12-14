#include "cv/find.h"
#include <algorithm>
#include <cmath>
#include <opencv2/imgproc/imgproc.hpp>

namespace mathocr {

namespace {

int right(const cv::Rect& r) { return r.x + r.width; }
int bottom(const cv::Rect& r) { return r.y + r.height; }
double midX(const cv::Rect& r) { return r.x + r.width / 2.0; }
double midY(const cv::Rect& r) { return r.y + r.height / 2.0; }
int overlapX(const cv::Rect& a, const cv::Rect& b) { return std::min(right(a), right(b)) - std::max(a.x, b.x); }

// Connected components of the ink, with size and direction.
std::vector<Piece> findPieces(const cv::Mat& ink, cv::Mat& labels) {
    cv::Mat stats, centers, depth;
    int n = cv::connectedComponentsWithStats(ink, labels, stats, centers, 8, CV_32S);
    cv::distanceTransform(ink, depth, cv::DIST_L2, 3);
    struct Sum { double xx = 0, yy = 0, xy = 0; float depth = 0; };
    std::vector<Sum> sums(n);
    for (int y = 0; y < ink.rows; y++) {
        const int* row = labels.ptr<int>(y);
        for (int x = 0; x < ink.cols; x++) {
            int i = row[x];
            if (!i) continue;
            double dx = x - centers.at<double>(i, 0), dy = y - centers.at<double>(i, 1);
            sums[i].xx += dx * dx, sums[i].yy += dy * dy, sums[i].xy += dx * dy;
            sums[i].depth = std::max(sums[i].depth, depth.at<float>(y, x));
        }
    }
    std::vector<Piece> out;
    for (int i = 1; i < n; i++) {
        Piece p;
        const int* s = stats.ptr<int>(i);
        p.box = cv::Rect(s[cv::CC_STAT_LEFT], s[cv::CC_STAT_TOP], s[cv::CC_STAT_WIDTH], s[cv::CC_STAT_HEIGHT]);
        p.area = s[cv::CC_STAT_AREA];
        double xx = sums[i].xx / p.area, yy = sums[i].yy / p.area, xy = sums[i].xy / p.area;
        double mid = (xx + yy) / 2, off = std::sqrt((xx - yy) * (xx - yy) / 4 + xy * xy);
        p.length = std::sqrt(12 * (mid + off)) + 1;
        p.width = std::sqrt(12 * std::max(0.0, mid - off)) + 1;
        p.pen = 2 * sums[i].depth;
        p.label = i;
        p.labels = {i};
        p.angle = std::atan2(2 * xy, xx - yy) / 2 * 180 / CV_PI;
        out.push_back(p);
    }
    return out;
}

// Typical height of a digit. Taller pieces count more, so specks don't matter.
double digitHeight(const std::vector<Piece>& pieces, int imageHeight) {
    std::vector<int> heights;
    double total = 0, seen = 0;
    for (const Piece& p : pieces)
        if (p.box.height >= 14 && p.box.height < imageHeight / 6 && p.box.width < p.box.height * 2.5) {
            heights.push_back(p.box.height);
            total += p.box.height;
        }
    std::sort(heights.begin(), heights.end());
    for (int h : heights)
        if ((seen += h) >= total / 2) return h;
    return 40;
}

bool isBar(const Piece& p, double digit) {
    if (p.length < digit * .2 || std::abs(p.angle) > 22) return false;
    bool line = p.length > p.width * 2.5 && p.width < p.pen * 1.7 + 2 && p.pen < digit * (p.length > digit * 1.5 ? .5 : .3);
    // A short, thick minus. Dots are rounder.
    bool stub = p.length > p.width * 1.6 && p.box.height < digit * .4 && p.area > p.length * p.width * .6;
    return line || stub;
}

// Is this flat stroke a wave, as in "≈"? Its middle line strays from the closest smooth curve, a parabola: a bowed bar
// doesn't. On generated pages it strays by 1.8% to 5.3% of its width in a "≈", and 0.2% to 1.3% in an "=".
bool isWave(const cv::Mat& mine) {
    std::vector<double> xs, ys;
    for (int x = 0; x < mine.cols; x++) {
        double sum = 0, n = 0;
        for (int y = 0; y < mine.rows; y++)
            if (mine.at<uchar>(y, x)) sum += y, n++;
        if (n) xs.push_back(x), ys.push_back(sum / n);
    }
    if (xs.size() < 8) return false;
    cv::Mat A(int(xs.size()), 3, CV_64F), b(int(xs.size()), 1, CV_64F), fit;
    for (size_t i = 0; i < xs.size(); i++) {
        double u = xs[i] / mine.cols;
        A.at<double>(int(i), 0) = 1, A.at<double>(int(i), 1) = u, A.at<double>(int(i), 2) = u * u, b.at<double>(int(i)) = ys[i];
    }
    cv::solve(A, b, fit, cv::DECOMP_SVD);
    double sum = 0;
    cv::Mat off = A * fit - b;
    for (int i = 0; i < off.rows; i++) sum += off.at<double>(i) * off.at<double>(i);
    double rms = std::sqrt(sum / off.rows);
    return rms > .3 && rms > xs.size() * .015;
}

// An "=" or "÷" whose parts touch: raise the threshold until they come apart. Glyph if it's neither.
Kind splitStack(const Piece& p, const cv::Mat& labels, const cv::Mat& dark, int level, double digit) {
    if (p.box.width > digit * 1.4 || p.box.height > digit * .8 || p.box.width < p.box.height * .9) return Kind::Glyph;
    cv::Mat mine = labels(p.box) == p.label, coreLabels;
    for (double t = .4; t < 1.5 && level * t < 255; t += .04) {
        cv::Mat core = (dark(p.box) > level * t) & mine;
        std::vector<Piece> bars, dots;
        bool other = false;
        for (const Piece& c : findPieces(core, coreLabels)) {
            bool centered = std::abs(midX(c.box) - p.box.width / 2.0) < p.box.width * .2;
            if (c.box.width > p.box.width * .6 && c.length > c.width * 1.8 && std::abs(c.angle) < 22) bars.push_back(c);
            else if (c.box.width < p.box.width * .5 && c.area > p.area * .03 && centered) dots.push_back(c);
            else if (c.area > p.area * .06) other = true;
        }
        if (other) continue;
        if (bars.size() == 2 && dots.empty() && std::abs(midY(bars[0].box) - midY(bars[1].box)) > p.box.height * .25) {
            bool waves = true;  // "≈": a glyph, for the CNN
            for (const Piece& b : bars) waves = waves && isWave(coreLabels(b.box) == b.label);
            return waves ? Kind::Glyph : Kind::Equals;
        }
        if (bars.size() == 1 && dots.size() == 2) {
            double bar = midY(bars[0].box);
            if ((midY(dots[0].box) < bar) != (midY(dots[1].box) < bar)) return Kind::Divide;
        }
    }
    return Kind::Glyph;
}

bool isDot(const Piece& p, double digit) {
    int lo = std::min(p.box.width, p.box.height), hi = std::max(p.box.width, p.box.height);
    return hi < digit * .42 && lo * 2.5 >= hi;
}

void join(Piece& into, Piece& other, Kind kind) {
    into.box |= other.box;
    into.area += other.area;
    into.length = std::max(into.length, other.length);
    into.kind = kind;
    into.labels.insert(into.labels.end(), other.labels.begin(), other.labels.end());
    other.gone = true;
}

// Smallest distance in pixels between two pieces, or `far` if it is at least that.
double distance(const Piece& a, const Piece& b, const cv::Mat& labels, double far) {
    int pad = int(far) + 1;
    cv::Rect page(0, 0, labels.cols, labels.rows);
    auto grown = [&](const cv::Rect& r) { return cv::Rect(r.x - pad, r.y - pad, r.width + 2 * pad, r.height + 2 * pad) & page; };
    cv::Rect roi = grown(a.box) & grown(b.box);
    double best = far;
    if (roi.area() <= 0) return best;
    cv::Mat others = labels(roi) != a.label, d;
    cv::distanceTransform(others, d, cv::DIST_L2, 3);
    for (int y = 0; y < roi.height; y++)
        for (int x = 0; x < roi.width; x++)
            if (labels.at<int>(roi.y + y, roi.x + x) == b.label) best = std::min(best, double(d.at<float>(y, x)));
    return best;
}

// A small box drawn with thin lines, such as the one for a missing number or a missing < >: ink all around its edge,
// and none inside. It stays whole, for the CNN.
bool isFrame(const Piece& p, const cv::Mat& labels, double digit) {
    const cv::Rect& b = p.box;
    if (b.width < digit * .6 || b.width > digit * 3 || b.height < digit * .6 || b.height > digit * 4) return false;
    if (b.width > b.height * 2 || b.height > b.width * 2.5 || p.area > b.area() * .35) return false;
    cv::Mat mine = labels(b) == p.label;
    int edge = std::max(2, int(std::min(b.width, b.height) * .15));
    cv::Mat inside = mine(cv::Rect(edge, edge, b.width - 2 * edge, b.height - 2 * edge));
    if (cv::countNonZero(inside) > inside.total() * .02) return false;
    // Each side: ink in most of its columns or rows.
    auto covered = [&](const cv::Mat& band, bool rows) {
        cv::Mat any;
        cv::reduce(band, any, rows ? 1 : 0, cv::REDUCE_MAX);
        return cv::countNonZero(any) > int(any.total() * .85);
    };
    return covered(mine.rowRange(0, edge), false) && covered(mine.rowRange(b.height - edge, b.height), false) &&
           covered(mine.colRange(0, edge), true) && covered(mine.colRange(b.width - edge, b.width), true);
}

// Cut long lines loose from the digits that touch them. The lines' ink moves to `lines`.
void cutLines(cv::Mat& ink, cv::Mat& lines, const std::vector<Piece>& pieces, const cv::Mat& labels, double digit) {
    for (const Piece& p : pieces) {
        if (p.box.width < digit * 1.4 || p.box.height < digit * .5 || p.box.height > digit * 6 || isBar(p, digit)) continue;
        if (isFrame(p, labels, digit)) continue;
        cv::Mat mine, runs, runLabels;
        cv::copyMakeBorder(labels(p.box) == p.label, mine, 1, 1, 1, 1, cv::BORDER_CONSTANT, cv::Scalar(0));
        cv::Mat k = cv::getStructuringElement(cv::MORPH_RECT, cv::Size(std::max(7, int(digit * .4)), 1));
        cv::morphologyEx(mine, runs, cv::MORPH_OPEN, k);
        for (const Piece& line : findPieces(runs, runLabels)) {
            // Straight enough. It may carry the roof of a 5 or 7 that touches it.
            bool straight = line.length > digit * 1.3 && line.width < digit * .35 && std::abs(line.angle) < 22;
            if (!straight || line.area / line.length > digit * .3) continue;
            cv::Mat pixels = (runLabels == line.label)(cv::Rect(1, 1, p.box.width, p.box.height));
            ink(p.box).setTo(0, pixels);
            lines(p.box).setTo(255, pixels);
        }
    }
}

// Blurry neighbors touch only through pale ink: raise the threshold until they come apart.
void splitBlurry(Clean& clean, const std::vector<Piece>& pieces, const cv::Mat& labels, double digit) {
    for (const Piece& p : pieces) {
        if (p.box.height < digit * .6 || p.box.height > digit * 1.8 || p.box.width < p.box.height) continue;
        cv::Mat mine = labels(p.box) == p.label, dark = clean.dark(p.box), coreLabels;
        for (double t = .5; t < .95; t += .07) {
            cv::Mat core = (dark > clean.level * t) & mine;
            std::vector<Piece> parts;
            for (const Piece& c : findPieces(core, coreLabels))
                if (c.box.height > p.box.height * .6) parts.push_back(c);
            bool apart = parts.size() > 1;
            for (const Piece& a : parts)
                for (const Piece& b : parts)
                    if (a.label != b.label && overlapX(a.box, b.box) > std::min(a.box.width, b.box.width) * .2) apart = false;
            if (!apart) continue;
            // Every pixel goes to its nearest part; clear the pixels where two parts meet.
            cv::Mat nearest(mine.size(), CV_32S, cv::Scalar(0)), best(mine.size(), CV_32F, cv::Scalar(1e9)), d;
            for (const Piece& c : parts) {
                cv::distanceTransform(coreLabels != c.label, d, cv::DIST_L2, 3);
                cv::Mat closer = d < best;
                nearest.setTo(c.label, closer);
                d.copyTo(best, closer);
            }
            cv::Mat ink = clean.ink(p.box);
            for (int y = 0; y < mine.rows; y++)
                for (int x = 0; x + 1 < mine.cols; x++) {
                    int here = nearest.at<int>(y, x);
                    bool seam = here != nearest.at<int>(y, x + 1) ||
                                (y + 1 < mine.rows && (here != nearest.at<int>(y + 1, x) || here != nearest.at<int>(y + 1, x + 1))) ||
                                (y > 0 && here != nearest.at<int>(y - 1, x + 1));
                    if (seam && mine.at<uchar>(y, x)) ink.at<uchar>(y, x) = 0;
                }
            break;
        }
    }
}

// A pale minus or fraction bar still counts if it's shaped like one, and has a digit next to it.
std::vector<Piece> faintMinuses(const Clean& clean, const std::vector<Piece>& pieces, double digit) {
    std::vector<Piece> out;
    cv::Mat labels;
    for (Piece& p : findPieces(clean.faint, labels)) {
        bool shaped = isBar(p, digit) && p.length > p.width * 2.2 && std::abs(p.angle) < 12 && p.area > p.length * p.width * .7;
        // A long one is an answer line, printed thin, as in "-6 - 5 = ____": right after a short bar, the "=".
        bool answer = shaped && p.length >= digit * 2 && p.length < digit * 16 &&
                      std::any_of(pieces.begin(), pieces.end(), [&](const Piece& g) {
                          if (g.gone || g.kind != Kind::Bar || g.line || g.length > digit * 1.2) return false;
                          double gap = p.box.x - right(g.box), above = midY(p.box) - midY(g.box);
                          return gap > -digit * .1 && gap < digit * 1.5 && above > -digit * .2 && above < digit * 1.1;
                      });
        if (answer) {
            p.kind = Kind::Bar;
            p.line = true;
            out.push_back(p);
            continue;
        }
        bool bar = shaped && p.length > digit * .3 && p.length < digit * 2;
        if (!bar) continue;
        bool near = std::any_of(pieces.begin(), pieces.end(), [&](const Piece& g) {
            if (g.gone || g.kind != Kind::Glyph || g.box.height < digit * .6 || g.box.height > digit * 1.6) return false;
            double gap = g.box.x - right(p.box);
            // Beside a digit, or between two rows of them.
            bool minus = p.length < digit * 1.1 && gap > -digit * .1 && gap < digit * 1.2 && std::abs(midY(g.box) - midY(p.box)) < digit * 1.1;
            // A fraction bar: right above or below the digit.
            double apart = std::max(g.box.y - bottom(p.box), p.box.y - bottom(g.box));
            bool fraction = p.length > digit * .6 && apart > -digit * .1 && apart < digit * .5 && overlapX(g.box, p.box) > g.box.width * .7;
            return minus || fraction;
        });
        if (!near) continue;
        p.kind = Kind::Bar;
        p.line = true;
        out.push_back(p);
    }
    return out;
}

// In small print a colon's dots are specks, or too faint to be ink. Two of them still make one, one above the other,
// between two glyphs as tall as digits and level with them: "33 : 2". Specks come back; faint dots are added.
std::vector<Piece> colonDots(const Clean& clean, std::vector<Piece>& pieces, double digit) {
    std::vector<Piece> faint, out;
    cv::Mat labels;
    for (Piece& p : findPieces(clean.faint, labels)) faint.push_back(p);
    std::vector<Piece*> dots;
    auto tiny = [&](const Piece& p) { return p.area >= 2 && p.box.width < digit * .3 && p.box.height < digit * .3; };
    for (Piece& p : faint)
        if (tiny(p)) dots.push_back(&p);
    for (Piece& p : pieces)
        if (p.gone && tiny(p) && p.box.height < digit * .3) dots.push_back(&p);
    auto beside = [&](double x, double y, int way) {
        return std::any_of(pieces.begin(), pieces.end(), [&](const Piece& g) {
            double gap = way < 0 ? x - right(g.box) : g.box.x - x;
            return !g.gone && g.kind == Kind::Glyph && g.box.height > digit * .7 && g.box.height < digit * 1.5 && gap > 0 &&
                   gap < digit && std::abs(midY(g.box) - y) < digit * .3;
        });
    };
    // The darkest spot right above a dot, where a colon's other dot would be: its darkness, and where it is.
    auto above = [&](const Piece& d, cv::Point& at) {
        int x0 = std::max(0, d.box.x - 1), x1 = std::min(clean.dark.cols, right(d.box) + 1);
        int y0 = std::max(0, int(midY(d.box) - digit * .8)), y1 = std::max(0, int(midY(d.box) - digit * .2));
        int best = 0;
        for (int y = y0; y < y1; y++)
            for (int x = x0; x < x1; x++)
                if (clean.dark.at<uchar>(y, x) > best) best = clean.dark.at<uchar>(y, x), at = {x, y};
        return best;
    };
    std::vector<Piece*> found;
    std::vector<Piece> made;
    made.reserve(dots.size());
    for (Piece* low : dots) {
        bool paired = false;
        for (Piece* top : dots) {
            double dy = midY(low->box) - midY(top->box), x = (midX(top->box) + midX(low->box)) / 2, y = (midY(top->box) + midY(low->box)) / 2;
            if (dy < digit * .2 || dy > digit * .8 || std::abs(midX(top->box) - midX(low->box)) > digit * .15) continue;
            if (beside(x, y, -1) && beside(x, y, 1)) found.push_back(top), found.push_back(low), paired = true;
        }
        // The top dot may be too pale for either: then it's a dark spot of its own, clear of the glyphs.
        cv::Point at;
        if (paired || above(*low, at) < clean.level * .3) continue;
        double x = midX(low->box), y = (midY(low->box) + at.y) / 2;
        if (!beside(x, y, -1) || !beside(x, y, 1)) continue;
        Piece top = *low;
        top.box = cv::Rect(at.x - low->box.width / 2, at.y - low->box.height / 2, low->box.width, low->box.height);
        made.push_back(top);
        found.push_back(low), found.push_back(&made.back());
    }
    for (Piece* p : found) {
        if (p->kind == Kind::Dot && !p->gone) continue;  // already taken
        p->kind = Kind::Dot;
        bool own = (!faint.empty() && p >= &faint.front() && p <= &faint.back()) || (!made.empty() && p >= &made.front() && p <= &made.back());
        if (own) {
            p->line = true;
            p->labels.clear();
            out.push_back(*p);
        } else {
            p->gone = false;
        }
    }
    return out;
}

// A "÷" whose dots are too small or pale to be ink, as in small print: a short bar with a dark spot right above and
// right below its middle, and nothing else there. Makes the two dots; the dot, bar, dot rule then makes the "÷".
std::vector<Piece> divideDots(const Clean& clean, const std::vector<Piece>& pieces, double digit) {
    std::vector<Piece> out;
    auto darkest = [&](const cv::Rect& r, cv::Point& at) {
        cv::Rect box = r & cv::Rect(0, 0, clean.dark.cols, clean.dark.rows);
        if (box.area() <= 0) return 0.0;
        double best = 0;
        cv::minMaxLoc(clean.dark(box), nullptr, &best, nullptr, &at);
        at += box.tl();
        return best;
    };
    for (const Piece& bar : pieces) {
        if (bar.gone || bar.line || bar.kind != Kind::Bar || bar.length < digit * .4 || bar.length > digit * 1.2 || std::abs(bar.angle) > 10) continue;
        double cx = midX(bar.box), cy = midY(bar.box), half = bar.box.width * .2 + 1;
        cv::Rect up(int(cx - half), int(cy - digit * .6), int(half * 2), int(digit * .45));
        cv::Rect down(int(cx - half), int(cy + digit * .15), int(half * 2), int(digit * .45));
        bool clear = std::none_of(pieces.begin(), pieces.end(), [&](const Piece& g) {
            return &g != &bar && !g.gone && (g.kind != Kind::Dot) && ((g.box & up).area() > 0 || (g.box & down).area() > 0);
        });
        bool dotted = std::any_of(pieces.begin(), pieces.end(), [&](const Piece& g) {
            return !g.gone && g.kind == Kind::Dot && ((g.box & up).area() > 0 || (g.box & down).area() > 0);
        });
        if (!clear || dotted) continue;
        // A dot is a small spot on its own, not part of a box's edge or anything else that's long.
        auto spot = [&](cv::Point at) {
            int r = int(digit * .6);
            cv::Rect roi = cv::Rect(at.x - r, at.y - r, 2 * r + 1, 2 * r + 1) & cv::Rect(0, 0, clean.dark.cols, clean.dark.rows);
            cv::Mat seen = clean.dark(roi) > clean.level * .3, labels, stats, centers;
            cv::connectedComponentsWithStats(seen, labels, stats, centers, 8, CV_32S);
            int mine = labels.at<int>(at - roi.tl());
            if (mine == 0) return false;
            const int* st = stats.ptr<int>(mine);
            return st[cv::CC_STAT_WIDTH] < digit * .3 && st[cv::CC_STAT_HEIGHT] < digit * .3;
        };
        cv::Point a, b;
        if (darkest(up, a) < clean.level * .3 || darkest(down, b) < clean.level * .3 || !spot(a) || !spot(b)) continue;
        for (cv::Point at : {a, b}) {
            Piece d = bar;
            d.kind = Kind::Dot, d.line = true, d.labels.clear(), d.gone = false;
            d.box = cv::Rect(at.x - 1, at.y - 1, 3, 3), d.area = 4, d.length = 3, d.width = 3;
            out.push_back(d);
        }
    }
    return out;
}

// Pale writing, such as pencil or a gray print, under a long line: the partial products of a long multiplication, or an
// answer. Too pale to be ink next to black print, but shaped like a digit. Its pixels join the ink.
void paleDigits(Clean& clean, const std::vector<Piece>& pieces, const cv::Mat& lines, double digit) {
    std::vector<cv::Rect> bars;
    cv::Mat lineLabels;
    for (const Piece& p : findPieces(lines, lineLabels))
        if (p.length > digit * 2 && std::abs(p.angle) < 12) bars.push_back(p.box);
    for (const Piece& p : pieces)
        if (isBar(p, digit) && p.length > digit * 2 && std::abs(p.angle) < 12) bars.push_back(p.box);
    if (bars.empty()) return;
    cv::Mat grown, pale, labels, stats, centers;
    cv::dilate(clean.ink | lines, grown, cv::Mat(), cv::Point(-1, -1), 1);
    pale = (clean.dark > int(clean.level * .3)) & ~grown;
    int n = cv::connectedComponentsWithStats(pale, labels, stats, centers, 8, CV_32S);
    for (int i = 1; i < n; i++) {
        const int* st = stats.ptr<int>(i);
        cv::Rect box(st[cv::CC_STAT_LEFT], st[cv::CC_STAT_TOP], st[cv::CC_STAT_WIDTH], st[cv::CC_STAT_HEIGHT]);
        bool shaped = box.height > digit * .7 && box.height < digit * 1.5 && box.width > digit * .1 && box.width < digit * 1.3 &&
                      st[cv::CC_STAT_AREA] > box.area() * .1 && st[cv::CC_STAT_AREA] < box.area() * .7;
        if (!shaped) continue;
        bool under = std::any_of(bars.begin(), bars.end(), [&](const cv::Rect& b) {
            double below = box.y - bottom(b);
            return below > -digit * .2 && below < digit * 4.5 && midX(box) > b.x - digit * .8 && midX(box) < right(b) + digit * .8;
        });
        if (!under) continue;
        double peak = 0;
        cv::minMaxLoc(clean.dark(box), nullptr, &peak, nullptr, nullptr, labels(box) == i);
        if (peak < clean.level * .4) continue;
        clean.ink(box).setTo(255, labels(box) == i);
    }
}

// One glyph alone, without its neighbors, scaled to fit the CNN's input. Proportions are kept.
std::vector<uint8_t> glyphImage(const Clean& clean, const Piece& p, const cv::Mat& labels) {
    const int kEdge = 2;  // pale pixels around the ink that still belong to the glyph
    cv::Rect roi = cv::Rect(p.box.x - kEdge, p.box.y - kEdge, p.box.width + 2 * kEdge, p.box.height + 2 * kEdge) &
                   cv::Rect(0, 0, labels.cols, labels.rows);
    cv::Mat mine = cv::Mat::zeros(roi.size(), CV_8U), others, ink, small;
    for (int label : p.labels) mine |= labels(roi) == label;
    if (p.clip.area() > 0) {
        cv::Mat inside = cv::Mat::zeros(roi.size(), CV_8U);
        cv::Rect own = p.clip & roi;
        if (own.area() > 0) inside(own - roi.tl()).setTo(255);
        mine &= inside;
    }
    others = (labels(roi) != 0) & ~mine;
    cv::dilate(mine, mine, cv::Mat(), cv::Point(-1, -1), kEdge);
    // Pale writing, as dark to the CNN as ink.
    double peak = 0;
    cv::minMaxLoc(clean.dark(roi), nullptr, &peak, nullptr, nullptr, mine);
    double level = peak < clean.level * .6 ? std::max(peak, 1.0) : clean.level;
    clean.dark(roi).convertTo(ink, CV_8U, 255.0 / level);
    ink.setTo(0, ~mine | others);

    const int kFit = kGlyphSize - 4;
    double scale = double(kFit) / std::max(roi.width, roi.height);
    cv::Size size(std::max(1, cvRound(roi.width * scale)), std::max(1, cvRound(roi.height * scale)));
    cv::resize(ink, small, size, 0, 0, scale < 1 ? cv::INTER_AREA : cv::INTER_LINEAR);
    cv::Mat out = cv::Mat::zeros(kGlyphSize, kGlyphSize, CV_8U);
    small.copyTo(out(cv::Rect((kGlyphSize - size.width) / 2, (kGlyphSize - size.height) / 2, size.width, size.height)));
    return std::vector<uint8_t>(out.datastart, out.dataend);
}

}  // namespace

Page::Page(const cv::Mat& rgb) : clean(cleanUp(rgb)) {
    std::vector<Piece>& ps = pieces;
    cv::Mat lineLabels, lines = cv::Mat::zeros(clean.ink.size(), CV_8U);
    ps = findPieces(clean.ink, labels);
    const double H = digit = digitHeight(ps, clean.ink.rows);
    cutLines(clean.ink, lines, ps, labels, H);
    ps = findPieces(clean.ink, labels);
    paleDigits(clean, ps, lines, H);
    ps = findPieces(clean.ink, labels);
    splitBlurry(clean, ps, labels, H);
    ps = findPieces(clean.ink, labels);

    for (Piece& p : ps) {
        bool edge = p.box.x <= 0 || p.box.y <= 0 || right(p.box) >= clean.ink.cols || bottom(p.box) >= clean.ink.rows;
        bool speck = p.area < std::max(8.0, H * H * .004);
        bool huge = p.box.height > H * 6;  // a frame, a drawing or the edge of the paper
        if (speck || huge || (edge && p.area > H * H * 4)) p.gone = true;
        else if ((p.kind = splitStack(p, labels, clean.dark, clean.level, H)) != Kind::Glyph) continue;
        else if (isBar(p, H)) p.kind = Kind::Bar;
        else if (isDot(p, H)) p.kind = Kind::Dot;
    }

    // Broken strokes: small pieces almost touching, one above the other, that make one digit together.
    for (bool again = true; again;) {
        again = false;
        for (Piece& a : ps)
            for (Piece& b : ps) {
                if (&a == &b || a.gone || b.gone || a.kind != Kind::Glyph || b.box.area() > a.box.area()) continue;
                cv::Rect both = a.box | b.box;
                if (both.height > H * 1.35 || both.width > H * 1.4) continue;
                double near = 0;
                if (b.kind == Kind::Glyph) {
                    bool stacked = overlapX(a.box, b.box) > b.box.width * .5;
                    bool crumb = b.box.height < a.box.height * .5 && b.box.width < a.box.width * .5;
                    near = stacked ? H * .14 : crumb ? H * .07 : 0;
                } else if (b.kind == Kind::Dot && midY(b.box) < a.box.y + a.box.height * .6) {
                    near = H * .08;
                } else if (b.kind == Kind::Bar && b.length < H) {
                    // The roof of a 5: starts above its middle and sticks out to the right.
                    bool roof = std::abs(midY(b.box) - a.box.y) < H * .25 && b.box.x > a.box.x + a.box.width * .15 &&
                                midX(b.box) > midX(a.box) + a.box.width * .15 && b.box.x < right(a.box) + H * .05;
                    near = roof ? H * .22 : overlapX(a.box, b.box) > b.box.width * .5 && b.length < H * .5 ? H * .08 : 0;
                }
                if (near <= 0 || distance(a, b, labels, near) >= near) continue;
                join(a, b, Kind::Glyph);
                again = true;
                for (int y = b.box.y; y < bottom(b.box); y++)
                    for (int x = b.box.x; x < right(b.box); x++)
                        if (labels.at<int>(y, x) == b.label) labels.at<int>(y, x) = a.label;
            }
    }
    for (Piece& p : findPieces(lines, lineLabels)) {
        p.kind = Kind::Bar;
        p.line = true;
        ps.push_back(p);
    }
    for (Piece& p : faintMinuses(clean, ps, H)) ps.push_back(p);
    for (Piece& p : colonDots(clean, ps, H)) ps.push_back(p);
    for (Piece& p : divideDots(clean, ps, H)) ps.push_back(p);

    auto each = [&](Kind ka, Kind kb, auto fn) {
        for (size_t i = 0; i < ps.size(); i++)
            for (size_t j = 0; j < ps.size(); j++)
                if (i != j && !ps[i].gone && !ps[j].gone && ps[i].kind == ka && ps[j].kind == kb) fn(ps[i], ps[j]);
    };

    // Dot, bar, dot -> divide.
    for (Piece& bar : ps) {
        if (bar.gone || bar.kind != Kind::Bar || bar.length > H * 1.3) continue;
        Piece *up = nullptr, *down = nullptr;
        for (Piece& d : ps) {
            if (d.gone || d.kind != Kind::Dot || std::abs(midX(d.box) - midX(bar.box)) > bar.box.width * .35) continue;
            double dy = midY(d.box) - midY(bar.box);
            if (std::abs(dy) > H * .6) continue;
            (dy < 0 ? up : down) = &d;
        }
        if (up && down) {
            join(bar, *up, Kind::Divide);
            join(bar, *down, Kind::Divide);
        }
    }
    // In tiny print the two lines of an "=" blur into one bar, much thicker than the page's fraction bars.
    if (H < 24) {
        std::vector<double> thickness;
        for (const Piece& p : ps)
            if (!p.gone && p.kind == Kind::Bar && p.length > H * .5 && p.length < H * 2.2) thickness.push_back(p.width);
        std::sort(thickness.begin(), thickness.end());
        for (Piece& p : ps)
            if (thickness.size() >= 6 && !p.gone && p.kind == Kind::Bar && p.box.width > H * .5 && p.box.width < H &&
                p.width > thickness[thickness.size() / 4] * 1.5 && p.box.width < p.box.height * 3)
                p.kind = Kind::Equals;
    }
    // Two wavy strokes, one above the other -> one glyph, for the CNN: "≈". A stroke is wavy where it spreads wider
    // across than its pen, which is just what keeps it from being a bar: no "=" is ever taken for one.
    auto wavy = [&](const Piece& p) {
        return (p.kind == Kind::Glyph || p.kind == Kind::Bar) && p.width >= p.pen * 1.7 + 2 && std::abs(p.angle) < 22 &&
               p.box.width > p.box.height * 1.6 && p.box.width > H * .25 && p.box.width < H * 1.4 && p.box.height < H * .45;
    };
    for (Piece& a : ps)
        for (Piece& b : ps) {
            if (&a == &b || a.gone || b.gone || !wavy(a) || !wavy(b)) continue;
            int lo = std::min(a.box.width, b.box.width), hi = std::max(a.box.width, b.box.width);
            double dy = midY(b.box) - midY(a.box);
            if (lo > hi * .5 && overlapX(a.box, b.box) > lo * .6 && dy > 0 && dy < H * .6) join(a, b, Kind::Glyph);
        }
    // Two bars -> equals. Two waves -> "≈", a glyph for the CNN.
    auto wave = [&](const Piece& p) { return !p.line && isWave(labels(p.box) == p.label); };
    each(Kind::Bar, Kind::Bar, [&](Piece& a, Piece& b) {
        int lo = std::min(a.box.width, b.box.width), hi = std::max(a.box.width, b.box.width);
        double dy = midY(b.box) - midY(a.box);
        if (hi < H * 1.4 && lo > hi * .5 && overlapX(a.box, b.box) > lo * .6 && dy > 0 && dy < H * .6)
            join(a, b, wave(a) && wave(b) ? Kind::Glyph : Kind::Equals);
    });
    // Glyph above a dot -> question mark. Its dot may be a small scribble.
    for (Piece& g : ps)
        for (Piece& d : ps) {
            bool dot = d.kind == Kind::Dot || (d.kind == Kind::Glyph && d.box.height < H * .5 && d.box.width < H * .5);
            if (g.gone || d.gone || &g == &d || !dot || g.kind != Kind::Glyph || g.box.height < H * .5) continue;
            bool below = midX(d.box) > g.box.x && midX(d.box) < right(g.box) && d.box.y > midY(g.box);
            if (below && d.box.y - bottom(g.box) < g.box.height * .3) join(g, d, Kind::Glyph);
        }
    // A dot drawn as a tiny circle may be in pieces.
    each(Kind::Dot, Kind::Dot, [&](Piece& a, Piece& b) {
        if ((a.box & b.box).area() > 0) join(a, b, Kind::Dot);
    });
    // Dot above a dot -> colon.
    each(Kind::Dot, Kind::Dot, [&](Piece& a, Piece& b) {
        if (a.box.width > a.box.height * 1.7 || b.box.width > b.box.height * 1.7) return;
        double dy = midY(b.box) - midY(a.box);
        if (dy > H * .2 && dy < H * .8 && std::abs(midX(a.box) - midX(b.box)) < H * .15) join(a, b, Kind::Colon);
    });
    for (Piece& p : ps)
        if (p.kind == Kind::Dot && p.box.height > p.box.width * 1.4) p.kind = Kind::Comma;

    ps.erase(std::remove_if(ps.begin(), ps.end(), [](const Piece& p) { return p.gone; }), ps.end());
}

std::vector<uint8_t> Page::image(const Piece& p) const { return glyphImage(clean, p, labels); }

cv::Mat Page::mask(const Piece& p, const cv::Rect& roi) const {
    cv::Mat out = cv::Mat::zeros(roi.size(), CV_8U);
    for (int label : p.labels) out |= labels(roi) == label;
    if (p.clip.area() > 0)
        for (int x = roi.x; x < right(roi); x++)
            if (x < p.clip.x || x >= right(p.clip)) out.col(x - roi.x).setTo(0);
    return out;
}

bool Page::close(const Piece& a, const Piece& b, double far) const {
    int pad = int(far) + 1;
    cv::Rect page(0, 0, labels.cols, labels.rows);
    auto grown = [&](const cv::Rect& r) { return cv::Rect(r.x - pad, r.y - pad, r.width + 2 * pad, r.height + 2 * pad) & page; };
    cv::Rect roi = grown(a.box) & grown(b.box);
    if (roi.area() <= 0) return false;
    cv::Mat d, near;
    cv::distanceTransform(mask(a, roi) == 0, d, cv::DIST_L2, 3);
    near = (d < far) & mask(b, roi);
    return cv::countNonZero(near) > 0;
}

Piece Page::joined(const Piece& a, const Piece& b) const {
    Piece p = a, other = b;
    join(p, other, Kind::Glyph);
    return p;
}

std::vector<int> Page::thinColumns(const Piece& p, size_t most) const {
    cv::Mat mine = mask(p, p.box);
    // Little ink, or a short outline: where two round digits touch there's much ink, but the outline pinches in.
    std::vector<int> ink(mine.cols), outline(mine.cols), order, out;
    for (int x = 0; x < mine.cols; x++) {
        int top = -1, end = -1;
        for (int y = 0; y < mine.rows; y++)
            if (mine.at<uchar>(y, x)) ink[x]++, end = y, top = top < 0 ? y : top;
        outline[x] = end - top;
    }
    for (int x = mine.cols / 5; x <= mine.cols * 4 / 5 && x < mine.cols; x++) order.push_back(x);
    for (const std::vector<int>* size : {&ink, &outline}) {
        std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return (*size)[a] < (*size)[b]; });
        size_t taken = 0;
        for (int x : order) {
            bool apart = std::all_of(out.begin(), out.end(), [&](int o) { return std::abs(o - x) > digit * .04; });
            if (apart && taken < most) out.push_back(x), taken++;
        }
    }
    for (int& x : out) x += p.box.x;
    return out;
}

std::pair<Piece, Piece> Page::split(const Piece& p, int x) const {
    auto half = [&](int x0, int x1) {
        Piece h = p;
        h.clip = h.box = cv::Rect(x0, p.box.y, x1 - x0, p.box.height);
        cv::Mat mine = mask(h, h.box);
        int top = 0, end = mine.rows, l = 0, r = mine.cols;
        while (top < end && !cv::countNonZero(mine.row(top))) top++;
        while (end > top && !cv::countNonZero(mine.row(end - 1))) end--;
        while (l < r && !cv::countNonZero(mine.col(l))) l++;
        while (r > l && !cv::countNonZero(mine.col(r - 1))) r--;
        h.box = cv::Rect(x0 + l, p.box.y + top, r - l, end - top);
        h.area = cv::countNonZero(mine);
        return h;
    };
    return {half(p.box.x, x), half(x, right(p.box))};
}

Symbol Page::symbol(const Piece& p) const {
    int x0 = cvRound(p.box.x / clean.scale), y0 = cvRound(p.box.y / clean.scale);
    int x1 = cvRound(right(p.box) / clean.scale), y1 = cvRound(bottom(p.box) / clean.scale);
    return {p.kind, {x0, y0, std::max(1, x1 - x0), std::max(1, y1 - y0)}, p.angle, {}};
}

std::vector<Symbol> findSymbols(const uint8_t* rgb, int width, int height, int stride) {
    Page page(cv::Mat(height, width, CV_8UC3, const_cast<uint8_t*>(rgb), stride));
    std::vector<Symbol> out;
    for (const Piece& p : page.pieces) {
        out.push_back(page.symbol(p));
        if (p.kind == Kind::Glyph) out.back().image = page.image(p);
    }
    return out;
}

const char* kindName(Kind kind) {
    switch (kind) {
        case Kind::Glyph: return "glyph";
        case Kind::Bar: return "bar";
        case Kind::Equals: return "equals";
        case Kind::Divide: return "divide";
        case Kind::Colon: return "colon";
        case Kind::Dot: return "dot";
        case Kind::Comma: return "comma";
    }
    return "";
}

}  // namespace mathocr
