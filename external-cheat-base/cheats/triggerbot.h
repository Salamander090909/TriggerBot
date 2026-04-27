#pragma once

#include "../memory/memory.h"

#include "../SDK/offsets.h"
#include "../SDK/client_dll.h"

#include <vector>

namespace triggerbot
{
	struct Vec3   { float x, y, z; };
	struct QAngle { float pitch, yaw, roll; };

	// Screen-space bounding box from YOLO detection (populated by execute_yolo).
	struct Box { float x1, y1, x2, y2; float conf; bool is_hit; };

	inline uintptr_t procID;
	inline uintptr_t module_base;

	// Aim threshold: cos(angle). 0.9997 ≈ 1.4°, 0.9994 ≈ 2°, 0.9986 ≈ 3°
	inline float aim_cos_threshold = 0.9994f;

	// Minimum milliseconds between shots (applies to both memory and YOLO modes).
	inline int shot_delay_ms = 200;

	// ───── Mode ───────────────────────────────────────────────────────────
	// false = original memory-based path (entity list + crosshair lookup).
	// true  = visual path: screenshot → YOLOv11 → fire if person box covers crosshair.
	// Toggle at runtime with F2.
	inline bool yolo_enabled = false;

	// Side length (pixels) of the square region around the crosshair we feed
	// to YOLO. Should match the model's input size — 640 for stock yolo11n.
	inline int   yolo_capture_size = 640;

	// debug state for UI (memory mode)
	inline int      dbg_crosshair_index = 0;
	inline int      dbg_target_pawn_idx = -1;
	inline int      dbg_enemy_health    = -1;
	inline BYTE     dbg_enemy_team      = 0;
	inline BYTE     dbg_local_team      = 0;
	inline BYTE     dbg_life_state      = 0xFF;
	inline bool     dbg_fired           = false;
	inline int      dbg_fire_count      = 0;
	inline int      dbg_enemies_seen    = 0;
	inline float    dbg_best_dot        = -1.0f;
	inline float    dbg_best_distance   = 0.0f;
	// diagnostic counters for the controller scan
	inline int      dbg_ctrl_found      = 0;   // controllers resolvable in entity list
	inline int      dbg_pawn_found      = 0;   // controllers whose pawn handle resolved
	inline int      dbg_cross_team      = -1;  // team byte at crosshair entity
	inline int      dbg_cross_hp        = -1;  // health at crosshair entity
	inline uintptr_t dbg_cross_ptr      = 0;   // pointer to crosshair entity

	// First-controller probe: shows raw handle values from a randomly chosen
	// non-local controller so we can compare m_hPawn (CBasePlayerController)
	// vs m_hPlayerPawn (CCSPlayerController) and their decoded indices.
	inline uint32_t dbg_probe_handle_a  = 0;   // m_hPawn        @ 0x6BC
	inline uint32_t dbg_probe_handle_b  = 0;   // m_hPlayerPawn  @ 0x904
	inline int      dbg_probe_idx_a     = -1;
	inline int      dbg_probe_idx_b     = -1;
	inline uintptr_t dbg_probe_ptr_a    = 0;
	inline uintptr_t dbg_probe_ptr_b    = 0;
	inline int      dbg_probe_ctrl_idx  = -1;  // which controller index we probed

	// debug state for UI (yolo mode)
	inline bool     dbg_yolo_ready          = false;
	inline int      dbg_yolo_detections     = 0;
	inline float    dbg_yolo_inference_ms   = 0.0f;
	inline bool     dbg_yolo_in_crosshair   = false;
	inline float    dbg_yolo_best_conf      = 0.0f;
	inline float    dbg_yolo_best_dist_px   = -1.0f;

	// Screen-space boxes from the latest YOLO frame — read by the overlay renderer.
	inline std::vector<Box> dbg_yolo_screen_boxes;

	// memory-mode tick (existing behavior).
	void execute();

	// yolo-mode tick. Captures the screen around the crosshair, runs the
	// network, and fires if a person detection covers the crosshair point.
	void execute_yolo();

	// One-time YOLO model load. Returns false on failure (missing file,
	// corrupt model, ORT init error). Safe to call only once.
	bool init_yolo(const wchar_t* model_path);
}
