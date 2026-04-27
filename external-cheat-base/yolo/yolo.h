#pragma once

#include <onnxruntime_cxx_api.h>

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace yolo
{
    struct Detection
    {
        // Bounding box in pixel coords of the *capture* image (not screen).
        // x,y is the box CENTER; w,h is full width/height.
        float x, y, w, h;
        float confidence;
        int   class_id;
    };

    class Detector
    {
    public:
        // Tunables — sane defaults for COCO/person on yolo11.
        float conf_threshold = 0.45f;
        float iou_threshold  = 0.50f;

        // -1 = keep all classes. 0 = COCO "person". CS2 player models hit this class
        // reliably enough for a learning prototype.
        int   target_class   = 0;

        bool Init(const wchar_t* model_path);
        bool Initialized() const { return session_ != nullptr; }

        // Run inference on a BGRA buffer (img_w*img_h*4 bytes).
        // Detections are written into `out` in capture-image pixel coords.
        bool Detect(const uint8_t* bgra, int img_w, int img_h,
                    std::vector<Detection>& out);

        int  InputSize() const { return input_size_; }
        const std::string& LastError() const { return last_error_; }

    private:
        std::unique_ptr<Ort::Env>     env_;
        std::unique_ptr<Ort::Session> session_;

        std::string input_name_;
        std::string output_name_;
        int         input_size_ = 640;

        std::string last_error_;

        void Preprocess(const uint8_t* bgra, int img_w, int img_h,
                        std::vector<float>& chw_out);
        void Postprocess(const float* data, int rows, int cols,
                         int img_w, int img_h,
                         std::vector<Detection>& out);
        void NMS(std::vector<Detection>& dets);
    };
}
