#include "cnn/repair.h"
#include <algorithm>

namespace mathocr {

namespace {

const float kSure = .8f;   // a piece this sure is never joined to another that sure, or split
const float kGood = .6f;   // a repaired symbol must be at least this sure,
const float kGain = .15f;  // and this much surer than before
const float kHalf = .9f;   // both halves of a split must be this sure: half of a 4 looks a lot like a 1
const size_t kCuts = 3;    // places to try to split a piece, of each sort

struct Change {
    float gain = 0;
    int a = -1, b = -1;  // pieces to replace; b = -1 for a split
    std::vector<Named> with;
};

// How sure the CNN is that this is one symbol.
float sure(const Named& n) {
    if (n.piece.kind != Kind::Glyph) return 0;
    return *std::max_element(n.scores.begin(), n.scores.end() - 1);  // the last class is "reject"
}

float sureDigit(const Named& n) { return *std::max_element(n.scores.begin(), n.scores.begin() + 10); }

}  // namespace

std::vector<Named> repair(const Page& page, const Classify& classify) {
    const double H = page.digit;
    auto name = [&](const Piece& p) {
        Named n{p, {}};
        if (p.kind == Kind::Glyph) n.scores = classify(page.image(p));
        return n;
    };
    std::vector<Named> all;
    for (const Piece& p : page.pieces) all.push_back(name(p));

    auto joinable = [&](const Named& a, const Named& b) {
        const Piece &p = a.piece, &q = b.piece;
        if (p.kind != Kind::Glyph || p.line || q.line || p.clip.area() > 0 || q.clip.area() > 0) return false;
        bool small = std::max(q.box.width, q.box.height) < H * .6;
        if (q.kind != Kind::Glyph && !(small && (q.kind == Kind::Bar || q.kind == Kind::Dot || q.kind == Kind::Comma))) return false;
        if (q.kind != Kind::Glyph && sure(a) >= kSure) return false;
        if (sure(a) >= kSure && sure(b) >= kSure) return false;
        cv::Rect both = p.box | q.box;
        return both.height <= H * 1.8 && both.width <= H * 1.4 && page.close(p, q, H * .15);
    };
    auto tryJoin = [&](int i, int j) {
        Change c;
        const Named &a = all[i], &b = all[j];
        if (!joinable(a, b)) return c;
        Named n = name(page.joined(a.piece, b.piece));
        float before = b.piece.kind == Kind::Glyph ? (sure(a) + sure(b)) / 2 : sure(a);
        if (sure(n) >= kGood && sure(n) >= before + kGain) c = {sure(n) - before, i, j, {n}};
        return c;
    };
    auto trySplit = [&](int i) {
        Change c;
        const Named& a = all[i];
        const cv::Rect& box = a.piece.box;
        if (a.piece.kind != Kind::Glyph || sure(a) >= kSure) return c;
        if (box.height < H * .6 || box.height > H * 1.8 || box.width < box.height * .8 || box.width > H * 2.4) return c;
        for (int x : page.thinColumns(a.piece, kCuts)) {
            auto halves = page.split(a.piece, x);
            if (std::min(halves.first.box.height, halves.second.box.height) < H * .5) continue;
            Named l = name(halves.first);
            if (sureDigit(l) < kHalf) continue;
            Named r = name(halves.second);
            float worst = std::min(sureDigit(l), sureDigit(r));
            if (worst >= kHalf && worst >= sure(a) + kGain && worst - sure(a) > c.gain) c = {worst - sure(a), i, -1, {l, r}};
        }
        return c;
    };

    // Try everything once. After a change, only what it touched needs another try.
    std::vector<Change> changes;
    auto consider = [&](Change c) {
        if (c.a >= 0) changes.push_back(std::move(c));
    };
    for (int i = 0; i < int(all.size()); i++) {
        consider(trySplit(i));
        for (int j = 0; j < int(all.size()); j++)
            if (i != j && (j > i || all[j].piece.kind != Kind::Glyph)) consider(tryJoin(i, j));
    }
    std::vector<bool> gone(all.size(), false);
    while (true) {
        const Change* best = nullptr;
        for (const Change& c : changes)
            if (!gone[c.a] && (c.b < 0 || !gone[c.b]) && (!best || c.gain > best->gain)) best = &c;
        if (!best) break;
        Change c = *best;
        gone[c.a] = true;
        if (c.b >= 0) gone[c.b] = true;
        for (const Named& n : c.with) {
            all.push_back(n);
            gone.push_back(false);
        }
        if (c.b < 0) continue;
        int i = int(all.size()) - 1;
        for (int j = 0; j < i; j++)
            if (!gone[j]) consider(tryJoin(i, j));
    }
    std::vector<Named> out;
    for (size_t i = 0; i < all.size(); i++)
        if (!gone[i]) out.push_back(all[i]);
    return out;
}

}  // namespace mathocr
