#include "application.hpp"

#include <iostream>

int main() {
    balance::Application application;
    auto result = application.run(std::filesystem::path(BODYBALANCE_ENGINE_ASSETS_DIR) / "shaders");
    if (!result) {
        std::cerr << result.error() << '\n';
        return 1;
    }
    return 0;
}
