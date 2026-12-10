#include "vision/hand_tracker.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstring>
#include <opencv2/imgproc.hpp>

namespace hollow::vision {
namespace {

constexpr int kPalmSize = 192;
constexpr int kHandSize = 224;
constexpr float kPalmScoreThresh = 0.5f;
constexpr float kHandConfThresh = 0.8f;

using Clock = std::chrono::steady_clock;
double msSince(Clock::time_point t) {
    return std::chrono::duration<double, std::milli>(Clock::now() - t).count();
}

// SSD anchors for BlazePalm 192x192: 24x24 grid x2, then 12x12 grid x6 = 2016.
const std::vector<cv::Point2f>& anchors() {
    static const std::vector<cv::Point2f> a = [] {
        std::vector<cv::Point2f> v;
        v.reserve(2016);
        for (auto [n, rep] : std::initializer_list<std::pair<int, int>>{{24, 2}, {12, 6}})
            for (int y = 0; y < n; ++y)
                for (int x = 0; x < n; ++x)
                    for (int r = 0; r < rep; ++r)
                        v.emplace_back((x + 0.5f) / n, (y + 0.5f) / n);
        return v;
    }();
    return a;
}

// NHWC float blob (the zoo ONNX models take NHWC).
cv::Mat toBlobNHWC(const cv::Mat& rgb8u) {
    cv::Mat f;
    rgb8u.convertTo(f, CV_32F, 1.0 / 255.0);  // new, continuous
    const int sz[] = {1, f.rows, f.cols, 3};
    cv::Mat blob(4, sz, CV_32F);
    std::memcpy(blob.ptr<float>(), f.ptr<float>(), f.total() * 3 * sizeof(float));
    return blob;
}

struct Crop {
    cv::Mat img;
    cv::Point b0, b1;  // clipped integer box in the source image
    cv::Point bias;    // source coords of the padded crop's top-left
    bool ok = false;
};

// Shift + enlarge a box, crop it, pad to a square (port of _cropAndPadFromPalm).
Crop cropAndPad(const cv::Mat& image, cv::Point2f p0, cv::Point2f p1, bool forRotation) {
    cv::Point2f wh = p1 - p0;
    if (!forRotation) {  // PALM_BOX_SHIFT_VECTOR = [0, -0.4]
        const cv::Point2f shift(0.f, -0.4f * wh.y);
        p0 += shift;
        p1 += shift;
    }
    const cv::Point2f c = (p0 + p1) * 0.5f;
    wh = p1 - p0;
    const float enlarge = forRotation ? 4.f : 3.f;
    const cv::Point2f half = wh * (enlarge * 0.5f);
    const cv::Point2f q0 = c - half, q1 = c + half;

    Crop out;
    out.b0 = {std::clamp(int(q0.x), 0, image.cols), std::clamp(int(q0.y), 0, image.rows)};
    out.b1 = {std::clamp(int(q1.x), 0, image.cols), std::clamp(int(q1.y), 0, image.rows)};
    if (out.b1.x - out.b0.x < 2 || out.b1.y - out.b0.y < 2) return out;

    const cv::Mat crop = image(cv::Rect(out.b0, out.b1));
    const int side = forRotation ? int(std::hypot(double(crop.rows), double(crop.cols)))
                                 : std::max(crop.rows, crop.cols);
    const int padH = side - crop.rows, padW = side - crop.cols;
    const int left = padW / 2, top = padH / 2;
    cv::copyMakeBorder(crop, out.img, top, padH - top, left, padW - left, cv::BORDER_CONSTANT,
                       cv::Scalar(0, 0, 0));
    out.bias = out.b0 - cv::Point(left, top);
    out.ok = true;
    return out;
}

}  // namespace

HandTracker::HandTracker(const std::string& palmModelPath, const std::string& landmarkModelPath) {
    palmNet_ = cv::dnn::readNet(palmModelPath);
    handNet_ = cv::dnn::readNet(landmarkModelPath);
    for (auto* n : {&palmNet_, &handNet_}) {
        n->setPreferableBackend(cv::dnn::DNN_BACKEND_OPENCV);
        n->setPreferableTarget(cv::dnn::DNN_TARGET_CPU);
    }
    palmOuts_ = palmNet_.getUnconnectedOutLayersNames();
    handOuts_ = handNet_.getUnconnectedOutLayersNames();
}

std::optional<Hand> HandTracker::track(const cv::Mat& bgr) {
    if (bgr.empty()) return std::nullopt;
    auto t0 = Clock::now();
    const auto palm = detectPalm(bgr);
    palmMs_ = msSince(t0);
    if (!palm) { landmarkMs_ = 0; return std::nullopt; }
    t0 = Clock::now();
    auto hand = detectLandmarks(bgr, *palm);
    landmarkMs_ = msSince(t0);
    return hand;
}

std::optional<HandTracker::Palm> HandTracker::detectPalm(const cv::Mat& bgr) {
    const int h = bgr.rows, w = bgr.cols;
    const float ratio = std::min(float(kPalmSize) / h, float(kPalmSize) / w);
    const int rh = int(h * ratio), rw = int(w * ratio);

    cv::Mat resized, padded, rgb;
    cv::resize(bgr, resized, {rw, rh});
    const int padH = kPalmSize - rh, padW = kPalmSize - rw;
    const int left = padW / 2, top = padH / 2;
    cv::copyMakeBorder(resized, padded, top, padH - top, left, padW - left, cv::BORDER_CONSTANT,
                       cv::Scalar(0, 0, 0));
    cv::cvtColor(padded, rgb, cv::COLOR_BGR2RGB);
    const cv::Point2f padBias(float(int(left / ratio)), float(int(top / ratio)));

    palmNet_.setInput(toBlobNHWC(rgb));
    std::vector<cv::Mat> outs;
    palmNet_.forward(outs, palmOuts_);
    if (outs.size() != 2) return std::nullopt;
    // (1,2016,18) boxes+landmarks and (1,2016,1) scores; identify by size.
    const cv::Mat& deltas = outs[0].total() > outs[1].total() ? outs[0] : outs[1];
    const cv::Mat& scores = outs[0].total() > outs[1].total() ? outs[1] : outs[0];
    const float* d = deltas.ptr<float>();
    const float* s = scores.ptr<float>();
    const auto& A = anchors();
    if (deltas.total() != A.size() * 18 || scores.total() != A.size()) return std::nullopt;

    // Single hand: take the best-scoring anchor (no NMS needed).
    size_t best = 0;
    float bestRaw = s[0];
    for (size_t i = 1; i < A.size(); ++i)
        if (s[i] > bestRaw) { bestRaw = s[i]; best = i; }
    const float score = 1.f / (1.f + std::exp(-bestRaw));
    if (score < kPalmScoreThresh) return std::nullopt;

    const float scale = float(std::max(w, h));
    const float* r = d + best * 18;
    const cv::Point2f a = A[best];
    const cv::Point2f c(r[0] / kPalmSize, r[1] / kPalmSize);
    const cv::Point2f half(r[2] / kPalmSize * 0.5f, r[3] / kPalmSize * 0.5f);

    Palm p;
    p.score = score;
    p.box[0] = (c - half + a) * scale - padBias;
    p.box[1] = (c + half + a) * scale - padBias;
    for (int i = 0; i < 7; ++i) {
        const cv::Point2f l(r[4 + 2 * i] / kPalmSize, r[5 + 2 * i] / kPalmSize);
        p.lm[i] = (l + a) * scale - padBias;
    }
    return p;
}

std::optional<Hand> HandTracker::detectLandmarks(const cv::Mat& bgr, const Palm& palm) {
    // 1. Wide crop around the palm so rotation never cuts off corners.
    const Crop c1 = cropAndPad(bgr, palm.box[0], palm.box[1], true);
    if (!c1.ok) return std::nullopt;
    cv::Mat rgb;
    cv::cvtColor(c1.img, rgb, cv::COLOR_BGR2RGB);
    const cv::Point2f bias(c1.bias);

    // 2. Rotate so the hand points up (wrist -> middle-finger base).
    cv::Point2f lm[7];
    for (int i = 0; i < 7; ++i) lm[i] = palm.lm[i] - bias;
    const cv::Point2f pb0 = cv::Point2f(c1.b0) - bias, pb1 = cv::Point2f(c1.b1) - bias;
    const cv::Point2f &p1 = lm[0], &p2 = lm[2];
    double rad = CV_PI / 2 - std::atan2(-(double(p2.y) - p1.y), double(p2.x) - p1.x);
    rad -= 2 * CV_PI * std::floor((rad + CV_PI) / (2 * CV_PI));
    const double angle = rad * 180.0 / CV_PI;

    const cv::Mat M = cv::getRotationMatrix2D((pb0 + pb1) * 0.5f, angle, 1.0);  // 2x3 CV_64F
    cv::Mat rotated;
    cv::warpAffine(rgb, rotated, M, rgb.size());

    cv::Point2f rmin(1e9f, 1e9f), rmax(-1e9f, -1e9f);
    for (const auto& p : lm) {
        const cv::Point2f q(float(M.at<double>(0, 0) * p.x + M.at<double>(0, 1) * p.y + M.at<double>(0, 2)),
                            float(M.at<double>(1, 0) * p.x + M.at<double>(1, 1) * p.y + M.at<double>(1, 2)));
        rmin = {std::min(rmin.x, q.x), std::min(rmin.y, q.y)};
        rmax = {std::max(rmax.x, q.x), std::max(rmax.y, q.y)};
    }

    // 3. Tight crop in the rotated image, run the landmark model.
    const Crop c2 = cropAndPad(rotated, rmin, rmax, false);
    if (!c2.ok) return std::nullopt;
    cv::Mat resized;
    cv::resize(c2.img, resized, {kHandSize, kHandSize}, 0, 0, cv::INTER_AREA);
    handNet_.setInput(toBlobNHWC(resized));
    std::vector<cv::Mat> outs;
    handNet_.forward(outs, handOuts_);
    if (outs.size() < 2 || outs[0].total() != 63 || outs[1].total() != 1) return std::nullopt;
    if (outs[1].ptr<float>()[0] < kHandConfThresh) return std::nullopt;
    const float* L = outs[0].ptr<float>();

    // 4. Undo crop scale, rotation and translation -> original frame pixels.
    const double s = std::max((c2.b1.x - c2.b0.x) / double(kHandSize), (c2.b1.y - c2.b0.y) / double(kHandSize));
    const cv::Mat R = cv::getRotationMatrix2D(cv::Point2f(0, 0), angle, 1.0);
    const double r00 = R.at<double>(0, 0), r01 = R.at<double>(0, 1), r10 = R.at<double>(1, 0), r11 = R.at<double>(1, 1);

    // Inverse of M: linear part transposed, translation -(Mlin^T * t).
    const double i00 = M.at<double>(0, 0), i01 = M.at<double>(1, 0), i10 = M.at<double>(0, 1), i11 = M.at<double>(1, 1);
    const double t0 = M.at<double>(0, 2), t1 = M.at<double>(1, 2);
    const double it0 = -(i00 * t0 + i01 * t1), it1 = -(i10 * t0 + i11 * t1);
    const cv::Point2f ctr((c2.b0.x + c2.b1.x) * 0.5f, (c2.b0.y + c2.b1.y) * 0.5f);
    const double ox = ctr.x * i00 + ctr.y * i01 + it0;
    const double oy = ctr.x * i10 + ctr.y * i11 + it1;

    Hand hand;
    for (int i = 0; i < 21; ++i) {
        const double lx = (L[3 * i] - kHandSize / 2.0) * s;
        const double ly = (L[3 * i + 1] - kHandSize / 2.0) * s;
        const double lz = L[3 * i + 2] * s;
        const double rx = lx * r00 + ly * r10;
        const double ry = lx * r01 + ly * r11;
        hand[i] = {float((rx + ox + c1.bias.x) / bgr.cols), float((ry + oy + c1.bias.y) / bgr.rows),
                   float(lz / bgr.cols)};
    }
    return hand;
}

}  // namespace hollow::vision
