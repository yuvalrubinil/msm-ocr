#pragma once

namespace mathocr {

// A recognized symbol, as grouping sees it.
struct Token {
    // '0'-'9' + * / = ? ( ) < >   '~' ≈   '-' any bar   '.' dot   ',' comma   '#' rejected by the CNN
    char ch;
    double x, y, w, h;
    float confidence = 1;
    double angle = 0;       // bars: degrees
    char digit = '0';       // the likeliest digit, whatever `ch` is
    float digitConfidence = 0;
    bool sure = false;      // a '/' that can't be a 1, such as ÷
};

}  // namespace mathocr
