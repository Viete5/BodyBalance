#include "core/application.hpp"
#include "scene/balance_scene.hpp"

#include <cstdio>
#include <exception>
#include <memory>

int main() {
    try {
        engine::core::ApplicationConfig config;
        config.title = "BodyBalance";
        config.assets_dir = BODYBALANCE_ENGINE_ASSETS_DIR;
        engine::core::Application application;
        return application.run(std::make_unique<balance::scene::BalanceScene>(), config);
    } catch (const std::exception& error) {
        std::fprintf(stderr, "%s\n", error.what());
        return 1;
    }
}
