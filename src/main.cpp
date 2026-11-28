#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#endif

#include "ui/GUIApplication.h"

int main(int argc, char* argv[]) {
    const char* configPath = (argc > 1 && argv[1] != nullptr) ? argv[1] : "config.txt";
    GUIApplication app(configPath);
    if (!app.initialize()) {
#ifdef _WIN32
        MessageBoxA(nullptr, "Failed to initialize CorePulse OS GUIApplication.", "CorePulse OS Error", MB_OK | MB_ICONERROR);
#endif
        return 1;
    }
    app.run();
    return 0;
}
