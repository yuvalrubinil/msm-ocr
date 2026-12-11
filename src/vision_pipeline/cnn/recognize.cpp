#include "cnn/recognize.h"
#include <algorithm>
#include "cnn/repair.h"

namespace mathocr {

std::vector<Token> recognize(const Page& page, const SymbolNet& net) {
    std::vector<Token> out;
    for (const Named& n : repair(page, [&](const std::vector<uint8_t>& image) { return net.run(image); })) {
        Symbol s = page.symbol(n.piece);
        Token k{'#', double(s.box.x), double(s.box.y), double(s.box.w), double(s.box.h)};
        k.angle = s.angle;
        switch (s.kind) {
            case Kind::Bar: k.ch = '-'; break;
            case Kind::Equals: k.ch = '='; break;
            case Kind::Divide: case Kind::Colon: k.ch = '/', k.sure = true; break;
            case Kind::Dot: k.ch = '.'; break;
            case Kind::Comma: k.ch = ','; break;
            case Kind::Glyph: {
                const Scores& p = n.scores;
                int best = int(std::max_element(p.begin(), p.end()) - p.begin());
                int digit = int(std::max_element(p.begin(), p.begin() + 10) - p.begin());
                k.ch = kClasses[best], k.confidence = p[best];
                k.digit = kClasses[digit], k.digitConfidence = p[digit];
            }
        }
        out.push_back(k);
    }
    return out;
}

}  // namespace mathocr
