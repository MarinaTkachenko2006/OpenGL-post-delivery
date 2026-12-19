#include <GL/glew.h>
#include <SFML/Graphics.hpp>
#include <SFML/OpenGL.hpp>

#include "scene.h"

int main() {
    sf::ContextSettings settings;
    settings.depthBits = 24;

    sf::Window window(
        sf::VideoMode({ 800, 600 }),
        "Field + Tree + Airship + Targets + Lamps",
        sf::Style::Default,
        sf::State::Windowed,
        settings
    );

    window.setVerticalSyncEnabled(true);
    window.setActive(true);
    glewInit();

    Scene scene;
    scene.init();

    sf::Clock clock;
    float elapsedTime = 0.0f;   // <-- накопитель времени

    while (window.isOpen()) {
        float dt = clock.restart().asSeconds();
        elapsedTime += dt;      // <-- растёт каждый кадр
        float timeSec = elapsedTime;

        while (const std::optional event = window.pollEvent()) {
            if (event->is<sf::Event::Closed>())
                window.close();
            else if (const auto* resized = event->getIf<sf::Event::Resized>())
                glViewport(0, 0, resized->size.x, resized->size.y);
        }

        scene.update(dt);

        auto sz = window.getSize();
        glClearColor(0.55f, 0.75f, 0.95f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        scene.draw((int)sz.x, (int)sz.y, timeSec);
        window.display();
    }

    scene.release();
    return 0;
}