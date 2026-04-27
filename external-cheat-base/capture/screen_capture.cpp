#include "screen_capture.h"

namespace capture
{
    bool BitBltRegion(int x, int y, int w, int h, std::vector<uint8_t>& out)
    {
        HDC screen_dc = GetDC(nullptr);
        if (!screen_dc) return false;

        HDC mem_dc = CreateCompatibleDC(screen_dc);
        if (!mem_dc) { ReleaseDC(nullptr, screen_dc); return false; }

        HBITMAP bmp = CreateCompatibleBitmap(screen_dc, w, h);
        if (!bmp)
        {
            DeleteDC(mem_dc);
            ReleaseDC(nullptr, screen_dc);
            return false;
        }

        HGDIOBJ old = SelectObject(mem_dc, bmp);

        // Pull pixels from desktop into the memory DC.
        BOOL blt_ok = BitBlt(mem_dc, 0, 0, w, h, screen_dc, x, y, SRCCOPY);

        // GetDIBits with negative biHeight gives top-down ordering, which matches
        // how ML pipelines expect images (origin at top-left).
        BITMAPINFOHEADER bi = {};
        bi.biSize        = sizeof(BITMAPINFOHEADER);
        bi.biWidth       = w;
        bi.biHeight      = -h;
        bi.biPlanes      = 1;
        bi.biBitCount    = 32;
        bi.biCompression = BI_RGB;

        out.resize((size_t)w * h * 4);
        int got = GetDIBits(mem_dc, bmp, 0, h, out.data(),
                            reinterpret_cast<BITMAPINFO*>(&bi), DIB_RGB_COLORS);

        SelectObject(mem_dc, old);
        DeleteObject(bmp);
        DeleteDC(mem_dc);
        ReleaseDC(nullptr, screen_dc);

        return blt_ok && got == h;
    }
}
