// Group symbols that are already known, to test grouping without the CNN. Used by score_exercises.py.
// Reads lines of "char x y w h sure", and "end" after each page. Prints one JSON document per page.
#include <cstdio>
#include <cstring>
#include "to_json/group.h"

int main() {
    char line[256];
    std::vector<mathocr::Token> tokens;
    while (fgets(line, sizeof line, stdin)) {
        mathocr::Token k{};
        int sure = 0;
        if (strcmp(line, "end\n") == 0) {
            printf("%s\n", mathocr::toJson(mathocr::group(tokens), true).c_str());
            tokens.clear();
        } else if (sscanf(line, "%c %lf %lf %lf %lf %d", &k.ch, &k.x, &k.y, &k.w, &k.h, &sure) == 6) {
            k.confidence = k.digitConfidence = 1;
            k.digit = k.ch >= '0' && k.ch <= '9' ? k.ch : '1';
            k.sure = sure;
            tokens.push_back(k);
        }
    }
}
