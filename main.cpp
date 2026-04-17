#include <SFML/Graphics.hpp>
#include <deque>
#include <random>
#include <sstream>

namespace {

constexpr int WIN_W = 960, WIN_H = 720;
constexpr int CELL = 24, COLS = 26, ROWS = 24;
constexpr int BOARD_X = 48, BOARD_Y = 110;
constexpr float BASE_SPEED = 0.22f;

enum class Direction { Up, Down, Left, Right };
enum class GameState  { Menu, Running, Paused, GameOver };

struct Button {
    sf::RectangleShape box;
    sf::Text label;

    bool contains(sf::Vector2f pt) const { return box.getGlobalBounds().contains(pt); }
    void draw(sf::RenderWindow& w) const { w.draw(box); w.draw(label); }

    void centerLabel() {
        auto b = label.getLocalBounds();
        auto s = box.getSize();
        auto p = box.getPosition();
        label.setPosition(p.x + (s.x - b.width) / 2.f - b.left,
                          p.y + (s.y - b.height) / 2.f - b.top - 2.f);
    }
};

class SnakeGame {
public:
    SnakeGame()
        : window(sf::VideoMode(WIN_W, WIN_H), "Snake SFML", sf::Style::Titlebar | sf::Style::Close),
          rng(std::random_device{}()) {
        window.setFramerateLimit(144);
        fontLoaded = font.loadFromFile("/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf");
        wastedLoaded = wastedTex.loadFromFile("/home/ghost/Downloads/wasted.png");
        if (wastedLoaded) wastedSpr.setTexture(wastedTex);
        setupUI();
        resetGame();
    }

    void run() {
        sf::Clock clock;
        while (window.isOpen()) {
            float dt = clock.restart().asSeconds();
            processEvents();
            update(dt);
            render();
        }
    }

private:
    // --- Core state ---
    sf::RenderWindow window;
    sf::Font font;
    bool fontLoaded = false;

    std::deque<sf::Vector2i> snake;
    sf::Vector2i food;
    Direction direction = Direction::Right;
    Direction nextDirection = Direction::Right;
    GameState state = GameState::Menu;

    float moveTimer = 0.f;
    int score = 0, bestScore = 0;
    std::mt19937 rng;

    // --- Assets ---
    sf::Texture wastedTex;
    sf::Sprite  wastedSpr;
    bool wastedLoaded = false;

    // --- UI elements ---
    sf::Text titleText, scoreText, bestText, overlayTitle, overlayBody;
    Button pauseBtn, restartBtn, quitBtn;

    // ==================== Setup ====================

    void setupUI() {
        if (!fontLoaded) return;

        auto makeText = [&](sf::Text& t, int size, sf::Color color, float x, float y, const std::string& str = "") {
            t.setFont(font);
            t.setCharacterSize(size);
            t.setFillColor(color);
            t.setPosition(x, y);
            if (!str.empty()) t.setString(str);
        };

        makeText(titleText,    40, {235, 245, 255}, 48.f,  24.f, "Snake Game");
        makeText(scoreText,    24, sf::Color::White, 650.f, 28.f);
        makeText(bestText,     20, {255, 210, 90},  650.f, 60.f);
        makeText(overlayTitle, 42, sf::Color::White, 0.f,   0.f);
        makeText(overlayBody,  22, {210, 220, 235}, 0.f,   0.f);

        auto makeButton = [&](Button& btn, float x, float y, float w, float h,
                              const std::string& text, sf::Color fill = {45, 95, 160}, sf::Color outline = {110, 170, 255}) {
            btn.box.setPosition(x, y);
            btn.box.setSize({w, h});
            btn.box.setFillColor(fill);
            btn.box.setOutlineThickness(2.f);
            btn.box.setOutlineColor(outline);
            btn.label.setFont(font);
            btn.label.setString(text);
            btn.label.setCharacterSize(22);
            btn.label.setFillColor(sf::Color::White);
            btn.centerLabel();
        };

        makeButton(pauseBtn,   700, 200, 210, 42, "Pause");
        makeButton(restartBtn, 700, 255, 210, 42, "Restart");
        makeButton(quitBtn,    700, 310, 210, 42, "Quit", {130, 40, 40}, {200, 80, 80});

        refreshScoreTexts();
    }

    // ==================== Game Logic ====================

    void resetGame() {
        snake = {{8, 12}, {7, 12}, {6, 12}};
        direction = nextDirection = Direction::Right;
        score = 0;
        moveTimer = 0.f;
        spawnFood();
        refreshScoreTexts();
    }

    void startGame() {
        resetGame();
        state = GameState::Running;
        updatePauseLabel();
    }

    void togglePause() {
        if (state == GameState::Running)      state = GameState::Paused;
        else if (state == GameState::Paused)   state = GameState::Running;
        updatePauseLabel();
    }

    void updatePauseLabel() {
        if (!fontLoaded) return;
        pauseBtn.label.setString(state == GameState::Paused ? "Resume" : "Pause");
        pauseBtn.centerLabel();
    }

    void refreshScoreTexts() {
        if (!fontLoaded) return;
        scoreText.setString("Score: " + std::to_string(score));
        bestText.setString("Best: " + std::to_string(bestScore));
    }

    void spawnFood() {
        std::uniform_int_distribution<int> xd(0, COLS - 1), yd(0, ROWS - 1);
        while (true) {
            sf::Vector2i c{xd(rng), yd(rng)};
            bool onSnake = false;
            for (auto& s : snake) if (s == c) { onSnake = true; break; }
            if (!onSnake) { food = c; return; }
        }
    }

    bool isOpposite(Direction a, Direction b) const {
        return (a == Direction::Up    && b == Direction::Down)  || (a == Direction::Down  && b == Direction::Up) ||
               (a == Direction::Left  && b == Direction::Right) || (a == Direction::Right && b == Direction::Left);
    }

    void advanceSnake() {
        direction = nextDirection;
        sf::Vector2i head = snake.front();

        switch (direction) {
        case Direction::Up:    --head.y; break;
        case Direction::Down:  ++head.y; break;
        case Direction::Left:  --head.x; break;
        case Direction::Right: ++head.x; break;
        }

        // Wall collision
        if (head.x < 0 || head.y < 0 || head.x >= COLS || head.y >= ROWS) {
            triggerGameOver();
            return;
        }
        // Self collision
        for (auto& s : snake) {
            if (s == head) { triggerGameOver(); return; }
        }

        snake.push_front(head);

        if (head == food) {
            score += 10;
            if (score > bestScore) bestScore = score;
            refreshScoreTexts();
            spawnFood();
        } else {
            snake.pop_back();
        }
    }

    void triggerGameOver() {
        state = GameState::GameOver;
        if (score > bestScore) bestScore = score;
        refreshScoreTexts();
        updatePauseLabel();
    }

    // ==================== Input ====================

    void processEvents() {
        sf::Event event{};
        while (window.pollEvent(event)) {
            if (event.type == sf::Event::Closed)
                window.close();
            if (event.type == sf::Event::KeyPressed)
                handleKey(event.key.code);
            if (event.type == sf::Event::MouseButtonPressed && event.mouseButton.button == sf::Mouse::Left) {
                auto pt = window.mapPixelToCoords({event.mouseButton.x, event.mouseButton.y});
                handleMouse(pt);
            }
        }
    }

    void handleMouse(sf::Vector2f pt) {
        if      (restartBtn.contains(pt)) startGame();
        else if (pauseBtn.contains(pt) && (state == GameState::Running || state == GameState::Paused)) togglePause();
        else if (quitBtn.contains(pt))    window.close();
    }

    void handleKey(sf::Keyboard::Key key) {
        if (key == sf::Keyboard::Escape) { window.close(); return; }
        if (key == sf::Keyboard::Enter && (state == GameState::Menu || state == GameState::GameOver)) { startGame(); return; }
        if (key == sf::Keyboard::P && (state == GameState::Running || state == GameState::Paused)) { togglePause(); return; }

        Direction req = nextDirection;
        bool valid = true;
        switch (key) {
        case sf::Keyboard::Up:    case sf::Keyboard::W: req = Direction::Up;    break;
        case sf::Keyboard::Down:  case sf::Keyboard::S: req = Direction::Down;  break;
        case sf::Keyboard::Left:  case sf::Keyboard::A: req = Direction::Left;  break;
        case sf::Keyboard::Right: case sf::Keyboard::D: req = Direction::Right; break;
        default: valid = false;
        }
        if (valid && !isOpposite(direction, req)) nextDirection = req;
    }

    // ==================== Update ====================

    void update(float dt) {
        if (state != GameState::Running) return;
        moveTimer += dt;
        float speed = std::max(0.06f, BASE_SPEED - score * 0.004f);
        if (moveTimer >= speed) {
            moveTimer = 0.f;
            advanceSnake();
        }
    }

    // ==================== Rendering ====================

    void render() {
        window.clear();

        // Background & top bar
        sf::RectangleShape bg({(float)WIN_W, (float)WIN_H});
        bg.setFillColor({15, 18, 28});
        window.draw(bg);
        sf::RectangleShape topBar({(float)WIN_W, 96.f});
        topBar.setFillColor({24, 32, 48});
        window.draw(topBar);

        // Board grid
        sf::RectangleShape board({(float)(COLS * CELL), (float)(ROWS * CELL)});
        board.setPosition(BOARD_X, BOARD_Y);
        board.setFillColor({28, 40, 35});
        board.setOutlineThickness(3.f);
        board.setOutlineColor({120, 180, 140});
        window.draw(board);

        for (int y = 0; y < ROWS; ++y)
            for (int x = 0; x < COLS; ++x) {
                sf::RectangleShape cell({CELL - 1.f, CELL - 1.f});
                cell.setPosition((float)(BOARD_X + x * CELL), (float)(BOARD_Y + y * CELL));
                cell.setFillColor((x + y) % 2 == 0 ? sf::Color{45, 76, 58} : sf::Color{54, 88, 67});
                window.draw(cell);
            }

        // Food
        sf::CircleShape apple(CELL / 2.f - 3);
        apple.setPosition((float)(BOARD_X + food.x * CELL + 3), (float)(BOARD_Y + food.y * CELL + 3));
        apple.setFillColor({240, 75, 75});
        apple.setOutlineThickness(2.f);
        apple.setOutlineColor({120, 10, 10});
        window.draw(apple);

        // Snake
        for (size_t i = 0; i < snake.size(); ++i) {
            sf::RectangleShape seg({CELL - 4.f, CELL - 4.f});
            seg.setPosition((float)(BOARD_X + snake[i].x * CELL + 2), (float)(BOARD_Y + snake[i].y * CELL + 2));
            seg.setFillColor(i == 0 ? sf::Color{255, 100, 30} : sf::Color{50, 205, 110});
            seg.setOutlineThickness(1.5f);
            seg.setOutlineColor(i == 0 ? sf::Color{200, 60, 10} : sf::Color{20, 80, 40});
            window.draw(seg);
        }

        // UI text & buttons
        if (fontLoaded) { window.draw(titleText); window.draw(scoreText); window.draw(bestText); }
        pauseBtn.draw(window);
        restartBtn.draw(window);
        quitBtn.draw(window);

        // State overlays
        if (state == GameState::Menu)
            drawOverlay("Welcome", "Press Enter to begin.\nUse WASD or Arrow keys to move.");
        else if (state == GameState::Paused)
            drawOverlay("Paused", "Press P or click Resume to continue.");
        else if (state == GameState::GameOver) {
            std::ostringstream oss;
            oss << "Final Score: " << score << "\nPress Enter or Restart to play again.";
            drawOverlay("Game Over", oss.str(), true);
        }

        window.display();
    }

    void drawOverlay(const std::string& title, const std::string& body, bool showWasted = false) {
        // Dim background
        sf::RectangleShape dim({(float)WIN_W, (float)WIN_H});
        dim.setFillColor({8, 10, 16, 180});
        window.draw(dim);

        // Card
        float cardH = (showWasted && wastedLoaded) ? 260.f : 240.f;
        float cardY = (WIN_H - cardH) / 2.f;
        sf::RectangleShape card({540.f, cardH});
        card.setPosition(180.f, cardY);
        card.setFillColor({24, 32, 48});
        card.setOutlineThickness(3.f);
        card.setOutlineColor({90, 150, 255});
        window.draw(card);

        // Wasted image (game over only)
        if (showWasted && wastedLoaded) {
            auto ts = wastedTex.getSize();
            float sc = std::min(480.f / ts.x, 200.f / ts.y);
            wastedSpr.setScale(sc, sc);
            wastedSpr.setPosition(180.f + (540.f - ts.x * sc) / 2.f, cardY + 20.f);
            window.draw(wastedSpr);
        } else if (fontLoaded) {
            // Text overlay (menu/pause)
            overlayTitle.setString(title);
            overlayBody.setString(body);
            auto tb = overlayTitle.getLocalBounds();
            overlayTitle.setPosition(450.f - tb.width / 2.f - tb.left, cardY + 35.f);
            overlayBody.setPosition(235.f, cardY + 105.f);
            window.draw(overlayTitle);
            window.draw(overlayBody);
        }
    }
};

} // namespace

int main() {
    SnakeGame game;
    game.run();
}
