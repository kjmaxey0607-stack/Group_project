
#include "GameEngine.h"
#include <QDir>
#include <QFile>
#include <QTextStream>
#include <QSaveFile>
#include <stdexcept>

Enemy::Enemy(int x, int y, int w, int h, int spd)
    : x(x), y(y), width(w), height(h), speed(spd), active(true) {
}

QString getScoreFile() {
    QString folder = QDir::homePath() + "/SkyDefender";
    QDir().mkpath(folder);
    return folder + "/bestscore.txt";
}

int loadBestScore() {
    try {
        QFile file(getScoreFile());

        if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            throw std::runtime_error("Could not open best score file.");
        }

        QTextStream in(&file);
        bool valid;
        int savedScore = in.readLine().toInt(&valid);

        if (!valid || savedScore < 0) {
            throw std::runtime_error("Invalid best score data.");
        }

        return savedScore;
    }
    catch (const std::exception&) {
        return 0;
    }
}

bool saveBestScore(int score) {
    try {
        if (score < 0) {
            throw std::invalid_argument("Score cannot be negative.");
        }

        QSaveFile file(getScoreFile());

        if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
            throw std::runtime_error("Could not open score file.");
        }

        QTextStream out(&file);
        out << score;

        if (out.status() != QTextStream::Ok) {
            throw std::runtime_error("Error writing score file.");
        }

        if (!file.commit()) {
            throw std::runtime_error("Could not save score file.");
        }

        return true;
    }
    catch (const std::exception&) {
        return false;
    }
}

QColor Enemy::getColor() const {
    return QColor(180, 70, 255);
}

QRect Enemy::getBounds() const {
    return QRect(x, y, width, height);
}

int Enemy::getY() const {
    return y;
}

bool Enemy::isActive() const {
    return active;
}

void Enemy::destroy() {
    active = false;
}

StandardEnemy::StandardEnemy(int x, int y)
    : Enemy(x, y, 36, 28, 1) {
}

void StandardEnemy::move() {
    y += speed;
}

FastEnemy::FastEnemy(int x, int y)
    : Enemy(x, y, 32, 26, 2), dir(1) {
}

void FastEnemy::move() {
    y += speed;
    x += dir * 2;

    if (x <= 10 || x >= 740)
        dir = -dir;
}

QColor FastEnemy::getColor() const {
    return QColor(255, 90, 90);
}

QRect Projectile::getBounds() const {
    return QRect(x, y, width, height);
}

SkyDefendingGame::SkyDefendingGame()
    : score(0), bestScore(loadBestScore()), lives(3),
    isRunning(false), isPaused(false), isGameOver(false),
    spawnCounter(0) {
    resetPositions();
    statusMessage = "Press Start to play.";
}

void SkyDefendingGame::resetPositions() {
    playerX = (ARENA_WIDTH - PLAYER_WIDTH) / 2;
    playerY = ARENA_HEIGHT - PLAYER_HEIGHT - 12;

    enemies.clear();
    shots.clear();
    spawnCounter = 0;
}

bool SkyDefendingGame::start() {
    if (isRunning && !isGameOver) {
        statusMessage = "Game is already running.";
        return false;
    }

    score = 0;
    lives = 3;
    isRunning = true;
    isPaused = false;
    isGameOver = false;

    resetPositions();
    spawnWave();

    statusMessage = "Game started.";
    return true;
}

void SkyDefendingGame::restart() {
    isRunning = false;
    start();
}

void SkyDefendingGame::togglePause() {
    if (!isRunning || isGameOver) {
        statusMessage = "No game to pause.";
        return;
    }

    isPaused = !isPaused;
    statusMessage = isPaused ? "Paused." : "Resumed.";
}

bool SkyDefendingGame::movePlayer(int direction) {
    if (!isRunning || isPaused || isGameOver)
        return false;

    int nextX = playerX + direction * PLAYER_SPEED;

    if (nextX < 0 || nextX > ARENA_WIDTH - PLAYER_WIDTH)
        return false;

    playerX = nextX;
    return true;
}

void SkyDefendingGame::addScore() {
    addScore(10);
}

void SkyDefendingGame::addScore(int points) {
    try {
        if (points <= 0) {
            throw std::invalid_argument("Points must be positive.");
        }

        int newScore = score + points;

        if (newScore > bestScore) {
            if (!saveBestScore(newScore)) {
                throw std::runtime_error("Could not save best score.");
            }

            bestScore = newScore;
        }

        score = newScore;
    }
    catch (const std::exception& e) {
        statusMessage = e.what();
    }
}

bool SkyDefendingGame::fire() {
    if (!isRunning || isPaused || isGameOver)
        return false;

    shots.push_back({
        playerX + PLAYER_WIDTH / 2 - 3,
        playerY - 14
        });

    return true;
}

void SkyDefendingGame::spawnWave() {
    for (int i = 0; i < 6; i++) {
        int x = 60 + i * 115;

        if (i % 2 == 0)
            enemies.push_back(std::make_unique<StandardEnemy>(x, 20));
        else
            enemies.push_back(std::make_unique<FastEnemy>(x, 20));
    }
}

void SkyDefendingGame::updateGameState() {
    if (!isRunning || isPaused || isGameOver)
        return;

    for (auto& s : shots) {
        s.y -= s.speed;

        if (s.y + s.height < 0)
            s.active = false;
    }

    for (auto& e : enemies) {
        e->move();

        if (e->getY() + 28 >= ARENA_HEIGHT) {
            e->destroy();
            lives--;

            if (lives <= 0) {
                lives = 0;
                isGameOver = true;
                isRunning = false;
                statusMessage = "Game over!";
                return;
            }
        }
    }

    for (auto& s : shots) {
        if (!s.active)
            continue;

        for (auto& e : enemies) {
            if (e->isActive() && s.getBounds().intersects(e->getBounds())) {
                s.active = false;
                e->destroy();
                addScore();
                break;
            }
        }
    }

    shots.erase(std::remove_if(shots.begin(), shots.end(),
        [](const Projectile& s) { return !s.active; }), shots.end());

    enemies.erase(std::remove_if(enemies.begin(), enemies.end(),
        [](const std::unique_ptr<Enemy>& e) { return !e->isActive(); }),
        enemies.end());

    spawnCounter++;

    if (enemies.empty() || spawnCounter >= 140) {
        spawnWave();
        spawnCounter = 0;
    }
}
