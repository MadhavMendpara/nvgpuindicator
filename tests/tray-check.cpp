#include "../src/icon.h"
#include <shellapi.h>
#include <stdio.h>

// Run while GPUIndicator is open. No clicks or changes to the user's settings.
int main() {
    HWND window = FindWindowW(L"GPUIndicator.RTX4050.Tray", L"GPU Indicator");
    if (!window) return 1;
    NOTIFYICONIDENTIFIER id = {};
    id.cbSize = sizeof(id);
    id.hWnd = window;
    id.uID = 1;
    RECT rect = {};
    HRESULT hr = Shell_NotifyIconGetRect(&id, &rect);
    printf("Tray lookup: 0x%08lx, bounds %ld,%ld - %ld,%ld\n",
           (DWORD)hr, rect.left, rect.top, rect.right, rect.bottom);
    if (FAILED(hr)) return 2;
    using gpu::State;
    State states[] = {State::On, State::Sleep, State::Absent,
                      State::Disabled, State::Unknown, State::Error};
    for (int n = 0; n < 20; ++n) {
        for (State state : states) {
            HICON icon = makeIcon(state, n % 2 == 0);
            if (!icon) return 3;
            if (!DestroyIcon(icon)) return 4;
        }
    }
    puts("Icon creation and cleanup passed.");
    return 0;
}
