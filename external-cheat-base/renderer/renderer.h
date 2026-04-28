#pragma once

#include "../memory/memory.h"
#include <d3d9.h>

#include "../math/vector.h"

// Screen dimensions resolved at runtime via GetSystemMetrics so the overlay
// matches the actual display, not a hardcoded 1080p assumption.
inline int ScreenWidth()  { return GetSystemMetrics(SM_CXSCREEN); }
inline int ScreenHeight() { return GetSystemMetrics(SM_CYSCREEN); }

namespace renderer
{
	struct Vec2
	{
		float x, y;
		Vec2() = default;
		Vec2(float x_, float y_) : x(x_), y(y_) {}
	};

	inline IDirect3D9* pD3D = nullptr;
	inline IDirect3DDevice9* pDevice = nullptr;

	inline MSG msg;
	inline bool running = true;

	bool init(HWND hwnd);
	void destroy();

	void frame();
	void handle_events();

	namespace draw
	{
		void line(Vec2 p1, Vec2 p2, D3DCOLOR color);
		void box(Vec2 tl, Vec2 br, D3DCOLOR color);
	}

};

namespace window
{
	HWND InitWindow(HINSTANCE hInstance);
	inline LRESULT CALLBACK WinProc(HWND hWnd, UINT message, WPARAM wParam, LPARAM lParam)
	{
		LRESULT Result = 0;
		switch (message)
		{
		case WM_DESTROY:
		{
			renderer::running = false;
			break;
		}
		case WM_CLOSE:
		{
			renderer::running = false;
			break;
		}
		default:
		{
			Result = DefWindowProc(hWnd, message, wParam, lParam);
			break;
		}

		}
		return Result;
	}


}


