#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <gl/GL.h>
#include <cstdio>
static bool closing = false;
static LRESULT CALLBACK WindowProc(HWND w, UINT m, WPARAM wp, LPARAM lp) {
    if (m == WM_CLOSE) {
        closing = true;
        return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
}
int WINAPI wWinMain(HINSTANCE instance, HINSTANCE, PWSTR, int) {
    WNDCLASSW wc{};
    wc.style = CS_OWNDC;
    wc.lpfnWndProc = WindowProc;
    wc.hInstance = instance;
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = L"Leon.TestHost";
    RegisterClassW(&wc);
    HWND w =
        CreateWindowW(wc.lpszClassName, L"Leon render smoke test", WS_OVERLAPPEDWINDOW | WS_VISIBLE,
                      120, 100, 960, 640, nullptr, nullptr, instance, nullptr);
    HDC dc = GetDC(w);
    PIXELFORMATDESCRIPTOR pf{sizeof(pf), 1,
                             PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER,
                             PFD_TYPE_RGBA, 32};
    int format = ChoosePixelFormat(dc, &pf);
    SetPixelFormat(dc, format, &pf);
    HGLRC context = wglCreateContext(dc);
    wglMakeCurrent(dc, context);
    ULONGLONG start = GetTickCount64();
    while (!closing && GetTickCount64() - start < 180000) {
        MSG m{};
        while (PeekMessageW(&m, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
        RECT r;
        GetClientRect(w, &r);
        glViewport(0, 0, r.right, r.bottom);
        glClearColor(.15f, .19f, .22f, 1);
        glClear(GL_COLOR_BUFFER_BIT);
        glBegin(GL_TRIANGLES);
        glColor3f(.22f, .35f, .30f);
        glVertex2f(-1, -1);
        glVertex2f(1, -1);
        glVertex2f(1, 1);
        glEnd();
        SwapBuffers(dc);
        Sleep(10);
    }
    wglMakeCurrent(nullptr, nullptr);
    wglDeleteContext(context);
    ReleaseDC(w, dc);
    DestroyWindow(w);
    return 0;
}
