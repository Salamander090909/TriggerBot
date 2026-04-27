# YOLO mode — setup & how it works

This adds a **visual** triggerbot path alongside the existing memory path. Instead
of reading the entity list to find enemies, it screenshots the area around the
crosshair, runs YOLOv11 over it, and fires when a `person` detection covers the
center pixel.

## What changed

```
external-cheat-base/
├── capture/
│   ├── screen_capture.h      ← GDI BitBlt → BGRA buffer
│   └── screen_capture.cpp
├── yolo/
│   ├── yolo.h                ← ONNX Runtime wrapper, NMS, postprocess
│   └── yolo.cpp
├── cheats/
│   ├── triggerbot.h          ← yolo_enabled flag, dbg_yolo_* fields
│   └── triggerbot.cpp        ← execute_yolo() + init_yolo()
├── main.cpp                  ← F2 toggle, model load, YOLO status panel
├── packages.config           ← + Microsoft.ML.OnnxRuntime 1.20.1
└── external-cheat-base.vcxproj  ← + ONNX targets import, + new files
```

## 1) Restore the ONNX Runtime NuGet

Open the solution in Visual Studio. The first build will trigger NuGet restore
automatically — but if it doesn't, right-click the solution → **Restore NuGet
Packages**. After that, this folder must exist:

```
packages/Microsoft.ML.OnnxRuntime.1.20.1/
```

The `.targets` file in there auto-adds the include path, links
`onnxruntime.lib`, and copies `onnxruntime.dll` to your build output. You don't
need to touch `AdditionalIncludeDirectories` or `AdditionalDependencies`.

> **GPU instead?** Replace `Microsoft.ML.OnnxRuntime` with
> `Microsoft.ML.OnnxRuntime.Gpu` in `packages.config` and update the targets
> import path in the `.vcxproj` to match. Then in `yolo.cpp::Init` append
> `OrtSessionOptionsAppendExecutionProvider_CUDA(opts, 0);`. Inference goes from
> ~30 ms to ~3 ms on a modern GPU.

## 2) Get a YOLOv11 ONNX model

The simplest path is Ultralytics' pretrained nano model. From a Python env:

```bash
pip install ultralytics
python -c "from ultralytics import YOLO; YOLO('yolo11n.pt').export(format='onnx', imgsz=640)"
```

This drops `yolo11n.onnx` next to the script. **Place it next to the built
exe** — i.e. `external-cheat-base/x64/Release/yolo11n.onnx`. The path resolver
in `main.cpp::PathNextToExe` looks there.

The stock model is trained on COCO; class **0 = person**, which is what
`yolo::Detector::target_class` filters on by default. CS2 player models hit
this class well enough to be a useful learning prototype. If you want to train
your own model on CS2-specific data later, point the exporter at your own
weights — the runtime code doesn't care.

## 3) Build & run

- Build **x64 / Release**.
- Launch CS2 (windowed-fullscreen recommended so screen-center == crosshair).
- Run `external-cheat-base.exe`.
- Press **F2** to toggle between *MEMORY* and *YOLO (visual)* modes.
- Press **F9** to exit.

The console UI now has a `--- YOLO ---` panel showing inference time, detection
count, best-confidence detection, distance from crosshair, and whether a box is
currently *over* the crosshair (= will fire).

## How the pipeline works

```
F2 → yolo_enabled=true
   ↓
execute_yolo() each tick:
  1. BitBlt a 640×640 square from screen center → BGRA buffer
  2. yolo::Detector::Detect(...)
       a. Preprocess: BGRA→RGB, resize to model input, normalize [0,1], CHW planar
       b. ORT Session::Run → output tensor [1, 84, 8400]
            • 84 = 4 bbox params (cx,cy,w,h) + 80 COCO class scores
            • 8400 = anchor predictions on the 640-input grid
       c. Postprocess: for each anchor, take max class score; keep if
            score > conf_threshold AND class == target_class
       d. NMS: sort by confidence, drop boxes with IoU > iou_threshold
            against a higher-scoring kept box
  3. Crosshair = (320, 320) in capture coords. If any kept box contains it,
     SendInput(LDOWN+LUP).
```

## Things to play with (good for learning)

- **`yolo::Detector::conf_threshold`** — tighten to fire only on confident
  detections; lower to fire on partial/obscured targets.
- **`triggerbot::yolo_capture_size`** — smaller (320) is faster and ignores
  enemies in your peripheral vision; larger means more compute per frame and
  potentially picking up things that aren't near the crosshair anyway.
- **Train your own** — the COCO `person` class is generic. A custom dataset of
  CS2 screenshots labeled with player bounding boxes (Roboflow makes this easy)
  trains a much sharper model. Export to ONNX, drop in, done.
- **DXGI Desktop Duplication** — replace `BitBlt` with the DXGI API for ~5x
  capture speed at 1080p. The current GDI path is the simplest possible
  starting point so you can read it end-to-end.
- **Async inference** — currently the main loop blocks on `Detect()`. Run it on
  a worker thread and have the main loop just check the latest result; this
  decouples capture rate from inference rate.

## Common build issues

| Error | Cause | Fix |
|---|---|---|
| `cannot open onnxruntime_cxx_api.h` | NuGet not restored | Right-click solution → Restore NuGet Packages, then rebuild |
| `LNK1104: cannot open file 'onnxruntime.lib'` | Targets import path wrong (e.g. wrong version) | Check the version in `packages.config` matches the folder under `packages/` and the path in the `.vcxproj` `<Import>` |
| Runtime: "session not initialized" | `yolo11n.onnx` not next to exe | Drop the file in `x64/Release/` |
| Crash in `Ort::Session` ctor | Wrong/corrupt model | Re-export with `imgsz=640` |
