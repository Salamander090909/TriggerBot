#pragma once

#include "../memory/memory.h"

#include "../SDK/offsets.h"
#include "../SDK/client_dll.h"

namespace triggerbot
{
	inline uintptr_t procID;
	inline uintptr_t module_base;

	// debug state for UI
	inline int      dbg_crosshair_index = 0;
	inline int      dbg_enemy_health    = -1;
	inline BYTE     dbg_enemy_team      = 0;
	inline BYTE     dbg_local_team      = 0;
	inline BYTE     dbg_life_state      = 0xFF;
	inline bool     dbg_fired           = false;
	inline int      dbg_fire_count      = 0;
	inline uintptr_t dbg_entity_ptr     = 0;
	inline uintptr_t dbg_list_entry     = 0;
	inline int       dbg_pawn_index     = -1;

	void execute();
}