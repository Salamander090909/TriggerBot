#include "yolo.h"

#include <algorithm>
#include <cmath>

namespace yolo
{
    static float IoU(const Detection& a, const Detection& b)
    {
        float ax1 = a.x - a.w * 0.5f, ay1 = a.y - a.h * 0.5f;
        float ax2 = a.x + a.w * 0.5f, ay2 = a.y + a.h * 0.5f;
        float bx1 = b.x - b.w * 0.5f, by1 = b.y - b.h * 0.5f;
        float bx2 = b.x + b.w * 0.5f, by2 = b.y + b.h * 0.5f;

        float ix1 = std::max(ax1, bx1), iy1 = std::max(ay1, by1);
        float ix2 = std::min(ax2, bx2), iy2 = std::min(ay2, by2);
        float iw  = std::max(0.0f, ix2 - ix1);
        float ih  = std::max(0.0f, iy2 - iy1);

        float inter = iw * ih;
        float uni   = a.w * a.h + b.w * b.h - inter;
        return uni > 0.0f ? inter / uni : 0.0f;
    }

    bool Detector::Init(const wchar_t* model_path)
    {
        try
        {
            env_ = std::make_unique<Ort::Env>(ORT_LOGGING_LEVEL_WARNING, "yolo");

            Ort::SessionOptions opts;
            opts.SetIntraOpNumThreads(1);
            opts.SetGraphOptimizationLevel(GraphOptimizationLevel::ORT_ENABLE_ALL);

            // CPU execution provider is the default. To use GPU you would swap the
            // NuGet to Microsoft.ML.OnnxRuntime.Gpu and append a CUDA EP here.

            session_ = std::make_unique<Ort::Session>(*env_, model_path, opts);

            Ort::AllocatorWithDefaultOptions allocator;
            auto in  = session_->GetInputNameAllocated(0, allocator);
            auto out = session_->GetOutputNameAllocated(0, allocator);
            input_name_  = in.get();
            output_name_ = out.get();

            // YOLOv11 export defaults to a fixed [1,3,640,640] input. If the model
            // was exported with --imgsz=N, the spatial dim of the input shape tells
            // us what N is; fall back to 640 otherwise.
            auto in_shape = session_->GetInputTypeInfo(0)
                                    .GetTensorTypeAndShapeInfo()
                                    .GetShape();
            if (in_shape.size() == 4 && in_shape[2] > 0)
                input_size_ = static_cast<int>(in_shape[2]);

            return true;
        }
        catch (const Ort::Exception& e)
        {
            last_error_ = e.what();
            session_.reset();
            return false;
        }
    }

    void Detector::Preprocess(const uint8_t* bgra, int img_w, int img_h,
                              std::vector<float>& chw_out)
    {
        // Nearest-neighbor resize to (input_size_, input_size_), BGRA -> RGB,
        // normalize to [0,1], emit as planar CHW. We capture at exactly the model
        // input size so the resize loop is a no-op identity in practice — it stays
        // here so the module also handles arbitrary capture sizes correctly.
        const int s = input_size_;
        chw_out.resize(static_cast<size_t>(3) * s * s);

        const int plane = s * s;
        for (int y = 0; y < s; ++y)
        {
            int src_y = y * img_h / s;
            for (int x = 0; x < s; ++x)
            {
                int src_x = x * img_w / s;
                const uint8_t* px = bgra + (src_y * img_w + src_x) * 4;
                int idx = y * s + x;
                chw_out[0 * plane + idx] = px[2] / 255.0f; // R
                chw_out[1 * plane + idx] = px[1] / 255.0f; // G
                chw_out[2 * plane + idx] = px[0] / 255.0f; // B
            }
        }
    }

    void Detector::Postprocess(const float* data, int rows, int cols,
                               int img_w, int img_h,
                               std::vector<Detection>& out)
    {
        // Output layout for yolo11/v8 (no objectness, class scores fused):
        //   shape [1, 4 + nc, num_anchors]
        //   row 0..3       = cx, cy, w, h (in network-input pixel space, 0..input_size_)
        //   row 4..4+nc-1  = per-class scores (already sigmoid'd)
        // We need element (channel, anchor) = data[channel * cols + anchor].
        const int nc = rows - 4;

        // Map from network-input pixels back to capture-image pixels.
        const float scale_x = static_cast<float>(img_w) / input_size_;
        const float scale_y = static_cast<float>(img_h) / input_size_;

        for (int a = 0; a < cols; ++a)
        {
            // Best class for this anchor.
            float best_score = 0.0f;
            int   best_cls   = -1;
            for (int c = 0; c < nc; ++c)
            {
                float s = data[(4 + c) * cols + a];
                if (s > best_score) { best_score = s; best_cls = c; }
            }

            if (best_score < conf_threshold) continue;
            if (target_class >= 0 && best_cls != target_class) continue;

            float cx = data[0 * cols + a] * scale_x;
            float cy = data[1 * cols + a] * scale_y;
            float w  = data[2 * cols + a] * scale_x;
            float h  = data[3 * cols + a] * scale_y;

            out.push_back(Detection{ cx, cy, w, h, best_score, best_cls });
        }
    }

    void Detector::NMS(std::vector<Detection>& dets)
    {
        std::sort(dets.begin(), dets.end(),
                  [](const Detection& a, const Detection& b) {
                      return a.confidence > b.confidence;
                  });

        std::vector<bool> keep(dets.size(), true);
        for (size_t i = 0; i < dets.size(); ++i)
        {
            if (!keep[i]) continue;
            for (size_t j = i + 1; j < dets.size(); ++j)
            {
                if (!keep[j]) continue;
                if (dets[i].class_id != dets[j].class_id) continue;
                if (IoU(dets[i], dets[j]) > iou_threshold)
                    keep[j] = false;
            }
        }

        std::vector<Detection> filtered;
        filtered.reserve(dets.size());
        for (size_t i = 0; i < dets.size(); ++i)
            if (keep[i]) filtered.push_back(dets[i]);

        dets.swap(filtered);
    }

    bool Detector::Detect(const uint8_t* bgra, int img_w, int img_h,
                          std::vector<Detection>& out)
    {
        out.clear();
        if (!session_) { last_error_ = "session not initialized"; return false; }

        std::vector<float> input;
        Preprocess(bgra, img_w, img_h, input);

        std::vector<int64_t> shape = { 1, 3, input_size_, input_size_ };
        Ort::MemoryInfo mem = Ort::MemoryInfo::CreateCpu(OrtArenaAllocator,
                                                        OrtMemTypeDefault);
        Ort::Value tensor = Ort::Value::CreateTensor<float>(
            mem, input.data(), input.size(), shape.data(), shape.size());

        const char* in_names[]  = { input_name_.c_str() };
        const char* out_names[] = { output_name_.c_str() };

        try
        {
            auto outputs = session_->Run(Ort::RunOptions{ nullptr },
                                         in_names, &tensor, 1,
                                         out_names, 1);

            if (outputs.empty())
            {
                last_error_ = "empty output";
                return false;
            }

            float* data = outputs[0].GetTensorMutableData<float>();
            auto info   = outputs[0].GetTensorTypeAndShapeInfo().GetShape();
            if (info.size() < 3)
            {
                last_error_ = "unexpected output rank";
                return false;
            }

            int dim1 = static_cast<int>(info[1]);
            int dim2 = static_cast<int>(info[2]);

            // Some Ultralytics exports produce [1, num_anchors, 4+nc] instead
            // of the expected [1, 4+nc, num_anchors]. The channel dim is much
            // smaller than the anchor dim (e.g. 84 vs 8400 for COCO @ 640), so
            // pick the smaller of the two as the channel count and transpose
            // the data into channel-major layout if needed.
            int rows, cols;
            if (dim1 <= dim2)
            {
                rows = dim1;
                cols = dim2;
                Postprocess(data, rows, cols, img_w, img_h, out);
            }
            else
            {
                rows = dim2;
                cols = dim1;
                std::vector<float> transposed(static_cast<size_t>(rows) * cols);
                for (int a = 0; a < cols; ++a)
                    for (int c = 0; c < rows; ++c)
                        transposed[c * cols + a] = data[a * rows + c];
                Postprocess(transposed.data(), rows, cols, img_w, img_h, out);
            }

            NMS(out);
            return true;
        }
        catch (const Ort::Exception& e)
        {
            last_error_ = e.what();
            return false;
        }
    }
}
