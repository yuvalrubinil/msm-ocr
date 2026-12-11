// Draw a box around every symbol in photos, or print the boxes.
//   find_symbols [--out folder] [--images file] photo.jpg ...
// Prints one JSON line per photo. With --out, also saves each photo with its boxes drawn.
// With --images, also saves the 32x32 image of every glyph, in order, one byte per pixel.
#include <chrono>
#include <cstdio>
#include <string>
#include <opencv2/highgui/highgui.hpp>
#include <opencv2/imgproc/imgproc.hpp>
#include "mathocr.h"

int main(int argc, char** argv) {
    std::string out;
    FILE* images = nullptr;
    for (int i = 1; i < argc; i++) {
        std::string path = argv[i];
        if (path == "--out" && i + 1 < argc) {
            out = argv[++i];
            continue;
        }
        if (path == "--images" && i + 1 < argc) {
            images = fopen(argv[++i], "wb");
            if (!images) {
                fprintf(stderr, "can't write %s\n", argv[i]);
                return 1;
            }
            continue;
        }
        cv::Mat bgr = cv::imread(path), rgb;
        if (bgr.empty()) {
            fprintf(stderr, "can't read %s\n", path.c_str());
            return 1;
        }
        cv::cvtColor(bgr, rgb, cv::COLOR_BGR2RGB);
        auto start = std::chrono::steady_clock::now();
        auto symbols = mathocr::findSymbols(rgb.data, rgb.cols, rgb.rows, int(rgb.step));
        double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();

        printf("{\"photo\": \"%s\", \"ms\": %.1f, \"symbols\": [", path.c_str(), ms);
        const char* comma = "";
        for (auto& s : symbols) {
            printf("%s{\"kind\": \"%s\", \"box\": [%d, %d, %d, %d]}", comma, mathocr::kindName(s.kind), s.box.x, s.box.y, s.box.w, s.box.h);
            comma = ", ";
            if (images) fwrite(s.image.data(), 1, s.image.size(), images);
            cv::Scalar color = s.kind == mathocr::Kind::Glyph ? cv::Scalar(0, 170, 0)
                             : s.kind == mathocr::Kind::Bar   ? cv::Scalar(0, 0, 255)
                                                              : cv::Scalar(220, 0, 200);
            cv::rectangle(bgr, cv::Rect(s.box.x - 2, s.box.y - 2, s.box.w + 4, s.box.h + 4), color, 2);
        }
        printf("]}\n");
        if (!out.empty()) {
            std::string name = path.substr(path.find_last_of('/') + 1);
            cv::imwrite(out + "/" + name, bgr);
        }
    }
    if (images && fclose(images) != 0) {
        fprintf(stderr, "can't save the images\n");
        return 1;
    }
}
