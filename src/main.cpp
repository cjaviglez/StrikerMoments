#include "game/Game.h"
#include <iostream>
#include <string>

int main(int argc, char* argv[]) {
    bool headlessCapture = false;
    std::string captureDir;

    for (int i = 1; i < argc; ++i) {
        std::string arg = argv[i];
        if (arg == "--capture-showcase" && i + 1 < argc) {
            headlessCapture = true;
            captureDir = argv[++i];
        }
    }

    soccer::Game game(!headlessCapture);
    if (headlessCapture) {
        game.captureShowcaseScreenshots(captureDir);
        return 0;
    }

    game.run();
    return 0;
}
