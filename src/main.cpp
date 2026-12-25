#include "lightfeather_engine.h"
#include "hunters_and_ducks.h"

// Entry point of the game layer: LightFeather Engine hosts the window and loop,
// HuntersAndDucks supplies the game logic via lightfeather::IGame.
int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int) {
    lightfeather::EngineConfig config;
    config.windowTitle = L"Hunters and Ducks (LightFeather Engine / DirectX 11)";
    config.windowClass = L"HuntersAndDucksWindow";
    config.width = 1280;
    config.height = 720;

    lightfeather::Engine engine(config);
    HuntersAndDucks game;
    return engine.Run(game);
}
