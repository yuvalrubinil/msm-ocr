// The pipeline: photo -> cv -> cnn -> to_json.
#include "mathocr.h"
#include <opencv2/core/core.hpp>
#include "to_json/group.h"
#include "cnn/recognize.h"
#include "cv/find.h"

namespace mathocr {

struct Engine::Impl {
    SymbolNet net;
    Impl(const std::string& param, const std::string& bin) : net(param, bin) {}
    Impl(const std::string& param, std::vector<uint8_t> bin) : net(param, std::move(bin)) {}
};

Engine::Engine(const std::string& paramPath, const std::string& binPath) : impl(new Impl(paramPath, binPath)) {}
Engine::Engine(const std::string& param, std::vector<uint8_t> bin) : impl(new Impl(param, std::move(bin))) {}
Engine::~Engine() = default;
bool Engine::ok() const { return impl->net.ok(); }

std::vector<Exercise> Engine::read(const uint8_t* rgb, int width, int height, int stride, size_t maxPieces) const {
    Page page(cv::Mat(height, width, CV_8UC3, const_cast<uint8_t*>(rgb), stride));
    if (maxPieces && page.pieces.size() > maxPieces) return {};
    return group(recognize(page, impl->net));
}

}  // namespace mathocr
