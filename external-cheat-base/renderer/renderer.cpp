#include "renderer.h"
#include "../cheats/triggerbot.h"

namespace
{
	// Pre-transformed vertex (XYZRHW) so we can feed pixel coordinates directly
	// without setting up a projection matrix — replaces what ID3DXLine did.
	struct LineVert { float x, y, z, rhw; D3DCOLOR color; };
	constexpr DWORD LINE_FVF = D3DFVF_XYZRHW | D3DFVF_DIFFUSE;
}

HWND window::InitWindow(HINSTANCE hInstance)
{
	HWND hwnd = NULL;

	// fill out the window class structure

	WNDCLASS wc = { };

	wc.lpfnWndProc = WinProc;
	wc.hInstance = hInstance;
	wc.lpszClassName = L"overlay";



	if (!RegisterClass(&wc))
		return 0;

	hwnd = CreateWindowEx(WS_EX_TOPMOST | WS_EX_TRANSPARENT | WS_EX_LAYERED, L"overlay", L"Overlay",
		WS_VISIBLE | WS_POPUP,
		0, 0, ScreenWidth(), ScreenHeight(),
		NULL, NULL, hInstance, NULL);

	if (!hwnd) return 0;

	// Single call: black is colorkey transparent, everything else fully opaque.
	SetLayeredWindowAttributes(hwnd, RGB(0, 0, 0), 255, LWA_COLORKEY | LWA_ALPHA);

	ShowWindow(hwnd, SW_SHOW);
	UpdateWindow(hwnd);

	return hwnd;
}

bool renderer::init(HWND hwnd)
{
	pD3D = Direct3DCreate9(D3D_SDK_VERSION);
	if (!pD3D)
		return false;



	// set the presentation parameters
	D3DPRESENT_PARAMETERS d3dpp = {};
	ZeroMemory(&d3dpp, sizeof(d3dpp));
	d3dpp.BackBufferWidth = ScreenWidth();
	d3dpp.BackBufferHeight = ScreenHeight();
	d3dpp.BackBufferCount = 1;
	d3dpp.BackBufferFormat = D3DFMT_X8R8G8B8;
	d3dpp.SwapEffect = D3DSWAPEFFECT_DISCARD;
	d3dpp.Windowed = true;
	d3dpp.EnableAutoDepthStencil = true;
	d3dpp.AutoDepthStencilFormat = D3DFMT_D16;
	d3dpp.FullScreen_RefreshRateInHz = D3DPRESENT_RATE_DEFAULT;


	if (FAILED(pD3D->CreateDevice(D3DADAPTER_DEFAULT,
		D3DDEVTYPE_HAL, hwnd,
		D3DCREATE_SOFTWARE_VERTEXPROCESSING,
		&d3dpp, &pDevice)))
		return false;

	// 2D overlay: no lighting, no depth, no culling. Without these the
	// pre-transformed vertex colors come out black or get clipped.
	pDevice->SetRenderState(D3DRS_LIGHTING, FALSE);
	pDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
	pDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);

	return true;

}

void renderer::frame()
{
	if (!pDevice) return;

	handle_events();
	pDevice->Clear(0, NULL, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, NULL, 1.0f, 0);

	pDevice->BeginScene();

	for (const auto& b : triggerbot::dbg_yolo_screen_boxes)
	{
		// Red = box being shot at, green = other detections.
		D3DCOLOR col = b.is_hit
			? D3DCOLOR_XRGB(255, 50,  50)
			: D3DCOLOR_XRGB(50,  255, 50);
		renderer::draw::box(Vec2(b.x1, b.y1), Vec2(b.x2, b.y2), col);
	}

	pDevice->EndScene();
	pDevice->Present(NULL, NULL, NULL, NULL);
}

void renderer::destroy()
{
	if (pDevice)
	{
		pDevice->Release();
		pDevice = NULL;
	}

	if (pD3D)
	{
		pD3D->Release();
		pD3D = NULL;
	}
}

void renderer::draw::line(Vec2 p1, Vec2 p2, D3DCOLOR color)
{
	if (!pDevice) return;

	LineVert verts[2] = {
		{ p1.x, p1.y, 0.0f, 1.0f, color },
		{ p2.x, p2.y, 0.0f, 1.0f, color }
	};

	pDevice->SetTexture(0, nullptr);
	pDevice->SetFVF(LINE_FVF);
	pDevice->DrawPrimitiveUP(D3DPT_LINELIST, 1, verts, sizeof(LineVert));
}

void renderer::draw::box(Vec2 tl, Vec2 br, D3DCOLOR color)
{
	if (!pDevice) return;

	LineVert verts[5] = {
		{ tl.x, tl.y, 0.0f, 1.0f, color },
		{ br.x, tl.y, 0.0f, 1.0f, color },
		{ br.x, br.y, 0.0f, 1.0f, color },
		{ tl.x, br.y, 0.0f, 1.0f, color },
		{ tl.x, tl.y, 0.0f, 1.0f, color }
	};

	pDevice->SetTexture(0, nullptr);
	pDevice->SetFVF(LINE_FVF);
	pDevice->DrawPrimitiveUP(D3DPT_LINESTRIP, 4, verts, sizeof(LineVert));
}

void renderer::handle_events()
{
	while (PeekMessage(&msg, NULL, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
        }
}

