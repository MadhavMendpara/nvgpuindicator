#pragma once
#include "gpu.h"

inline bool lightTaskbar() {
    DWORD light = 0, bytes = sizeof(light);
    return RegGetValueW(HKEY_CURRENT_USER,
        L"Software\\Microsoft\\Windows\\CurrentVersion\\Themes\\Personalize",
        L"SystemUsesLightTheme", RRF_RT_REG_DWORD, nullptr, &light, &bytes)
        == ERROR_SUCCESS && light != 0;
}

namespace silhouette {
inline float square(float v) { return v*v; }
inline float clamp(float v, float lo, float hi) {
    return v < lo ? lo : v > hi ? hi : v;
}
inline bool rounded(float x, float y, float left, float top, float w, float h, float r) {
    return square(x-clamp(x,left+r,left+w-r)) +
           square(y-clamp(y,top+r,top+h-r)) <= r*r;
}

// Rotate the sample through one blade's polygon, six times around the hub.
inline bool fan(float x, float y) {
    if (x*x+y*y < 2.34f) return true;
    struct Point { float x, y; };
    constexpr Point blade[] = {
        {-.67f,0}, {-.42f,-1.9f}, {-.7f,-3}, {-1.4f,-3.67f},
        {-.45f,-3.89f}, {.45f,-3.87f}, {1.07f,-3.55f}, {1.37f,-2.96f},
        {1.4f,-2.05f}, {1,0}
    };
    for (int i=0; i<6; ++i) {
        if (y<0 && x>=-1.4f && x<=1.4f) {
            bool inside = false;
            Point a = blade[ARRAYSIZE(blade)-1];
            for (Point b : blade) {
                if ((a.y>y) != (b.y>y) && x < (b.x-a.x)*(y-a.y)/(b.y-a.y)+a.x)
                    inside = !inside;
                a=b;
            }
            if (inside) return true;
        }
        float nx = .5f*x - .8660254f*y;
        y = .8660254f*x + .5f*y;
        x = nx;
    }
    return false;
}

// 20-unit design grid. Cutouts use transparency over the Windows taskbar.
inline DWORD pixel(gpu::State state, bool light, float x, float y) {
    using gpu::State;
    DWORD color;
    switch (state) {
        case State::On: color = light ? 0x007C68 : 0x6FE1BE; break;
        case State::Sleep: color = light ? 0xBA6400 : 0xFFB52E; break;
        case State::Absent:
        case State::Disabled: {
            color = light ? 0x646C77 : 0x98A1AF;
            float t = clamp((x-y+20)*.5f,2.5f,17.5f);
            float dist = square(x-t)+square(y+t-20);
            if (dist <= square(2.05f)) return dist <= square(.95f) ? color : 0;
            break;
        }
        default: {
            color = light ? 0xB42B20 : 0xFF8276;
            float d = square(x-16.8f)+square(y-15.2f);
            if (d <= square(3.6f)) {
                if (d > square(2.96f)) return 0;
                if (rounded(x,y,16.25f,13,1.1f,2.95f,.55f) ||
                    square(x-16.8f)+square(y-16.94f)<.37f) return light ? 0xFFFFFF : 0x12151A;
                return light ? 0xC83631 : 0xFF887C;
            }
        }
    }
    if (x<4) {
        bool bracket = rounded(x,y,.17f,2,2.96f,1.4f,.7f) ||
            rounded(x,y,1.77f,2,1.36f,16.2f,.68f) ||
            rounded(x,y,.9f,5.2f,2.1f,3.35f,.45f) ||
            rounded(x,y,.9f,11,2.1f,3.6f,.45f);
        return bracket ? color : 0;
    }
    if (y>15.85f) {
        bool pins = rounded(x,y,5.4f,14.7f,2.6f,2.85f,.46f) ||
            rounded(x,y,8.9f,14.7f,7.6f,2.85f,.46f);
        return pins ? color : 0;
    }
    if (y<4.05f || (x>6 && !rounded(x,y,4,4.05f,15.6f,11.8f,1.5f))) return 0;
    x -= 13.65f;
    y -= 9.95f;
    return x*x+y*y >= square(4.78f) || fan(x,y) ? color : 0;
}
}

inline HICON makeIcon(gpu::State state, bool light = lightTaskbar()) {
    int size = GetSystemMetrics(SM_CXSMICON);
    if (size < 16 || size > 128) size = 32;
    BITMAPINFO bi = {};
    bi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bi.bmiHeader.biWidth = size;
    bi.bmiHeader.biHeight = -size;
    bi.bmiHeader.biPlanes = 1;
    bi.bmiHeader.biBitCount = 32;
    void* buffer = nullptr;
    HBITMAP color = CreateDIBSection(nullptr, &bi, DIB_RGB_COLORS, &buffer, nullptr, 0);
    if (!color) return nullptr;
    auto pixels = static_cast<DWORD*>(buffer);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            unsigned a = 0, r = 0, g = 0, b = 0;
            for (int sy = 0; sy < 4; ++sy) {
                for (int sx = 0; sx < 4; ++sx) {
                    DWORD rgb = silhouette::pixel(state, light, (4*x+sx+.5f)*5/size,
                                                   (4*y+sy+.5f)*5/size);
                    if (rgb) a += 255;
                    r += rgb >> 16;
                    g += (rgb >> 8) & 255;
                    b += rgb & 255;
                }
            }
            *pixels++ = ((a/16)<<24) | ((r/16)<<16) | ((g/16)<<8) | (b/16);
        }
    }
    BYTE zero[128*128/8] = {};
    HBITMAP mask = CreateBitmap(size, size, 1, 1, zero);
    ICONINFO ii = {TRUE, 0, 0, mask, color};
    HICON icon = mask ? CreateIconIndirect(&ii) : nullptr;
    if (mask) DeleteObject(mask);
    DeleteObject(color);
    return icon;
}
