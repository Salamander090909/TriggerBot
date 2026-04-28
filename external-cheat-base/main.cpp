#include "cheats/triggerbot.h"
#include "renderer/renderer.h"
#include <cstdio>
#include <cstring>
#include <cmath>
#include <string>

static HANDLE hConsole = nullptr;

static void SetColor(WORD attr)
{
    SetConsoleTextAttribute(hConsole, attr);
}

// Builds an absolute path to a file living next to the running executable.
// Used so the model path doesn't depend on the current working directory.
static std::wstring PathNextToExe(const wchar_t* filename)
{
    wchar_t buf[MAX_PATH] = {};
    GetModuleFileNameW(nullptr, buf, MAX_PATH);
    std::wstring path(buf);
    size_t cut = path.find_last_of(L"\\/");
    if (cut != std::wstring::npos) path.resize(cut + 1);
    path += filename;
    return path;
}

static void PrintStatus()
{
    COORD pos = { 0, 0 };
    SetConsoleCursorPosition(hConsole, pos);

    bool procFound   = triggerbot::procID != 0;
    bool moduleFound = triggerbot::module_base != 0;
    bool ready       = procFound && moduleFound;

    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY);
    printf("=== TriggerBot Debug ===                    \n\n");

    printf("CS2 process : ");
    if (procFound) { SetColor(FOREGROUND_GREEN | FOREGROUND_INTENSITY); printf("FOUND    \n"); }
    else           { SetColor(FOREGROUND_RED   | FOREGROUND_INTENSITY); printf("NOT FOUND\n"); }

    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    printf("client.dll  : ");
    if (moduleFound) { SetColor(FOREGROUND_GREEN | FOREGROUND_INTENSITY); printf("FOUND    \n"); }
    else             { SetColor(FOREGROUND_RED   | FOREGROUND_INTENSITY); printf("NOT FOUND\n"); }

    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    printf("\nMode        : ");
    if (triggerbot::yolo_enabled) { SetColor(FOREGROUND_BLUE | FOREGROUND_GREEN | FOREGROUND_INTENSITY); printf("YOLO (visual) \n"); }
    else                          { SetColor(FOREGROUND_RED  | FOREGROUND_GREEN | FOREGROUND_INTENSITY); printf("MEMORY        \n"); }
    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    printf("Triggerbot  : ");
    if (ready) { SetColor(FOREGROUND_GREEN | FOREGROUND_INTENSITY); printf("RUNNING  \n"); }
    else       { SetColor(FOREGROUND_RED   | FOREGROUND_INTENSITY); printf("WAITING  \n"); }

    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY);
    printf("\n--- Local ---                              \n");
    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    printf("Local team  : %d                              \n", triggerbot::dbg_local_team);
    printf("Crosshair id: %d (engine hint)                \n", triggerbot::dbg_crosshair_index);

    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY);
    printf("\n--- Crosshair lookup ---                   \n");
    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    printf("Cross ptr   : ");
    if (triggerbot::dbg_cross_ptr) printf("0x%llX                  \n", triggerbot::dbg_cross_ptr);
    else                           printf("NULL                              \n");
    printf("Cross team  : %d                              \n", triggerbot::dbg_cross_team);
    printf("Cross hp    : %d                              \n", triggerbot::dbg_cross_hp);

    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY);
    printf("\n--- Controller scan ---                    \n");
    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    printf("Ctrls found : %d / 64                          \n", triggerbot::dbg_ctrl_found);
    printf("Pawns found : %d                              \n", triggerbot::dbg_pawn_found);
    printf("Enemies seen: %d                              \n", triggerbot::dbg_enemies_seen);

    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY);
    printf("\n--- YOLO ---                               \n");
    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    printf("Model       : ");
    if (triggerbot::dbg_yolo_ready) { SetColor(FOREGROUND_GREEN | FOREGROUND_INTENSITY); printf("LOADED   \n"); }
    else                            { SetColor(FOREGROUND_RED   | FOREGROUND_INTENSITY); printf("NOT LOADED\n"); }
    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    printf("Inference   : %.2f ms                         \n", triggerbot::dbg_yolo_inference_ms);
    printf("Detections  : %d                              \n", triggerbot::dbg_yolo_detections);
    printf("Best conf   : %.2f                            \n", triggerbot::dbg_yolo_best_conf);
    printf("Best dist   : ");
    if (triggerbot::dbg_yolo_best_dist_px >= 0.0f)
        printf("%.0f px from crosshair          \n", triggerbot::dbg_yolo_best_dist_px);
    else
        printf("--                              \n");
    printf("In crosshair: ");
    if (triggerbot::dbg_yolo_in_crosshair) { SetColor(FOREGROUND_GREEN | FOREGROUND_INTENSITY); printf("YES      \n"); }
    else                                   { SetColor(FOREGROUND_RED   | FOREGROUND_INTENSITY); printf("no       \n"); }
    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);

    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY);
    printf("\n--- Memory mode target ---                 \n");
    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    printf("Best target : ");
    if (triggerbot::dbg_target_pawn_idx >= 0) {
        SetColor(FOREGROUND_GREEN | FOREGROUND_INTENSITY);
        printf("pawn %d (team %d, hp %d)            \n",
               triggerbot::dbg_target_pawn_idx,
               triggerbot::dbg_enemy_team,
               triggerbot::dbg_enemy_health);
    } else {
        SetColor(FOREGROUND_RED | FOREGROUND_INTENSITY);
        printf("none in aim                              \n");
    }
    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);

    printf("Aim cos     : ");
    if (triggerbot::dbg_best_dot > -1.0f) {
        float deg = acosf(triggerbot::dbg_best_dot) * 180.0f / 3.14159265f;
        printf("%.4f (%.2f deg, dist %.0f)         \n",
               triggerbot::dbg_best_dot, deg, triggerbot::dbg_best_distance);
    } else {
        printf("--                                       \n");
    }

    float deg_thr = acosf(triggerbot::aim_cos_threshold) * 180.0f / 3.14159265f;
    printf("Threshold   : %.4f (%.2f deg)              \n",
           triggerbot::aim_cos_threshold, deg_thr);

    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY);
    printf("\n--- Actions ---                            \n");
    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    printf("Last shot   : ");
    if (triggerbot::dbg_fired) { SetColor(FOREGROUND_GREEN | FOREGROUND_INTENSITY); printf("FIRED  \n"); }
    else                       { SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE); printf("--     \n"); }
    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
    printf("Total shots : %d                              \n", triggerbot::dbg_fire_count);

    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE | FOREGROUND_INTENSITY);
    printf("\nF2 = toggle YOLO/Memory mode               \n");
    printf("F9 = exit                                  \n");
    SetColor(FOREGROUND_RED | FOREGROUND_GREEN | FOREGROUND_BLUE);
}

int WINAPI WinMain(_In_ HINSTANCE hInstance, _In_opt_ HINSTANCE hPrevInstance,
    _In_ LPSTR lpCmdLine, _In_ int nCmdShow)
{
    AllocConsole();
    FILE* fp = nullptr;
    freopen_s(&fp, "CONOUT$", "w", stdout);
    hConsole = GetStdHandle(STD_OUTPUT_HANDLE);

    CONSOLE_CURSOR_INFO ci = { 1, FALSE };
    SetConsoleCursorInfo(hConsole, &ci);
    SetConsoleTitleA("TriggerBot");

    triggerbot::procID    = memory::GetProcID(L"cs2.exe");
    triggerbot::module_base = memory::GetModuleBaseAddress(triggerbot::procID, L"client.dll");

    // Try to load the YOLO model from the exe folder. Failure is non-fatal —
    // the user can still run in memory mode; the YOLO toggle just won't do
    // anything until the model is present.
    std::wstring model_path = PathNextToExe(L"yolo11n.onnx");
    triggerbot::init_yolo(model_path.c_str());

    // Create the transparent D3D9 overlay window for YOLO bounding-box display.
    // Non-fatal: if it fails we simply run without visual overlay.
    HWND overlay_hwnd = window::InitWindow(hInstance);
    if (overlay_hwnd)
        renderer::init(overlay_hwnd);

    PrintStatus();

    int  ui_tick   = 0;
    bool prev_f2   = false;

    while (!(GetAsyncKeyState(VK_F9) & 0x8000))
    {
        // Edge-detect F2 so a single press flips the mode once instead of
        // toggling every iteration the key is held.
        bool f2 = (GetAsyncKeyState(VK_F2) & 0x8000) != 0;
        if (f2 && !prev_f2)
            triggerbot::yolo_enabled = !triggerbot::yolo_enabled;
        prev_f2 = f2;

        if (!triggerbot::procID || !triggerbot::module_base)
        {
            triggerbot::procID      = memory::GetProcID(L"cs2.exe");
            triggerbot::module_base = memory::GetModuleBaseAddress(triggerbot::procID, L"client.dll");
            PrintStatus();
            Sleep(1000);
            continue;
        }

        if (triggerbot::yolo_enabled)
            triggerbot::execute_yolo();
        else
            triggerbot::execute();

        // Render overlay every tick (draws YOLO boxes in YOLO mode, nothing otherwise).
        if (renderer::pDevice)
            renderer::frame();

        // YOLO inference is much slower than memory reads, so refresh the UI
        // every tick in YOLO mode (otherwise stats lag) but only every 10
        // ticks in memory mode (otherwise console flickers).
        int ui_period = triggerbot::yolo_enabled ? 1 : 10;
        if (++ui_tick >= ui_period)
        {
            PrintStatus();
            ui_tick = 0;
        }

        // YOLO inference takes tens of ms by itself, so it self-paces. Memory
        // mode is just a few cheap reads per iteration — without a sleep it
        // pegs a core at 100%.
        if (!triggerbot::yolo_enabled)
            Sleep(1);
    }

    renderer::destroy();
    if (memory::gHandle)
        CloseHandle(memory::gHandle);
    FreeConsole();
    return 0;
}
