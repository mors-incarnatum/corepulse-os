#ifdef _WIN32
#pragma comment(linker, "/SUBSYSTEM:windows /ENTRY:mainCRTStartup")
#endif

#include "ui/GUIApplication.h"
#include "controller/OSKernelController.h"
#include <iostream>

int main(int argc, char* argv[]) {
    const char* configPath = (argc > 1 && argv[1] != nullptr) ? argv[1] : "config.txt";
    GUIApplication app;
    if (!app.initialize(configPath)) {
        std::cerr << "Failed to initialize GUIApplication.\n";
        return 1;
    }
    app.run();
    return 0;
}
