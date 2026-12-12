// Read the exercises in photos.
//   read_math [--details] [--guesses] [--model folder] [--out folder] photo.jpg ...
// Prints one JSON document per photo. With --out, also saves each as <photo>.json, and the photo with what was read drawn on it.
#include <algorithm>
#include <chrono>
#include <cstdio>
#include <string>
#include <opencv2/highgui/highgui.hpp>
#include <opencv2/imgproc/imgproc.hpp>
#include "mathocr.h"

int main(int argc, char** argv) {
    std::string model = "assets/model", out;
    std::vector<std::string> photos;
    bool details = false, guesses = false;
    for (int i = 1; i < argc; i++) {
        std::string a = argv[i];
        if (a == "--model" && i + 1 < argc) model = argv[++i];
        else if (a == "--out" && i + 1 < argc) out = argv[++i];
        else if (a == "--details") details = true;
        else if (a == "--guesses") guesses = true;
        else photos.push_back(a);
    }
    mathocr::Engine engine(model + "/symbols.param", model + "/symbols.bin");
    if (!engine.ok()) {
        fprintf(stderr, "can't load the model from %s\n", model.c_str());
        return 1;
    }
    for (const std::string& path : photos) {
        cv::Mat bgr = cv::imread(path), rgb;
        if (bgr.empty()) {
            fprintf(stderr, "can't read %s\n", path.c_str());
            return 1;
        }
        cv::cvtColor(bgr, rgb, cv::COLOR_BGR2RGB);
        auto start = std::chrono::steady_clock::now();
        auto exercises = engine.read(rgb.data, rgb.cols, rgb.rows, int(rgb.step));
        double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
        std::string json = mathocr::toJson(exercises, details, guesses);
        printf("%s\n", json.c_str());
        size_t sure = std::count_if(exercises.begin(), exercises.end(), [](const mathocr::Exercise& e) { return !e.guessed; });
        fprintf(stderr, "%s: %zu exercises, %.0f ms\n", path.c_str(), sure, ms);
        if (out.empty()) continue;
        std::string name = out + "/" + path.substr(path.find_last_of('/') + 1);
        if (FILE* f = fopen((name + ".json").c_str(), "w")) {
            fprintf(f, "%s\n", json.c_str());
            fclose(f);
        }
        for (auto& e : exercises) {
            cv::Scalar color = e.confidence > .7 ? cv::Scalar(0, 150, 0) : cv::Scalar(0, 120, 255);
            cv::rectangle(bgr, cv::Rect(e.box.x - 6, e.box.y - 6, e.box.w + 12, e.box.h + 12), color, 2);
            cv::putText(bgr, e.text, cv::Point(e.box.x, e.box.y + e.box.h + 34), cv::FONT_HERSHEY_SIMPLEX, 1, color, 2);
        }
        cv::imwrite(name, bgr);
    }
}
