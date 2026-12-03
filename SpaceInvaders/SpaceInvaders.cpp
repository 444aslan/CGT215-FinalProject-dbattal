// CGT 215 Final Project - Space Invaders (+ Mothership boss fight)
// Aslan Battal
//
// Built with SFML + SFPhysics (same libraries as the labs).
// Everything is loaded relative to the project folder, so run from Visual Studio
// (Debug > Start) or keep the images/ and audio/ folders next to the .exe.
//
//   images/player.png        cannon
//   images/alien_top.png     top row aliens        (30 pts)
//   images/alien_mid.png     middle two rows       (20 pts)
//   images/alien_bottom.png  bottom two rows       (10 pts)
//   images/mothership.png    boss
//   images/background.png    OPTIONAL backdrop
//
//   audio/shoot.mp3  audio/alien_shoot.mp3  audio/explosion.mp3  audio/player_hit.mp3
//   audio/menu.mp3   audio/game.mp3         audio/gameover.mp3   audio/victory.mp3
//   (for each audio file the game tries .ogg, then .wav, then .mp3 -
//    older SFML can't read .mp3, so keep an .ogg copy if you hear nothing)
//
//   arial.ttf                font (falls back to C:/Windows/Fonts/arial.ttf)

#include <SFML/Graphics.hpp>
#include <SFML/Audio.hpp>
#include <SFPhysics.h>
#include <iostream>
#include <fstream>
#include <memory>
#include <string>
#include <cstdlib>
#include <ctime>

using namespace std;
using namespace sf;
using namespace sfp;

// ---------------------------------------------------------------- constants
const int WINDOW_WIDTH = 800;
const int WINDOW_HEIGHT = 600;
const int PHYSICS_TICK_MS = 5;           // small ticks so fast bullets don't tunnel

// file names (change here if your files are named differently)
const string PLAYER_IMG = "images/player.png";
const string ALIEN_TOP_IMG = "images/alien_top.png";
const string ALIEN_MID_IMG = "images/alien_mid.png";
const string ALIEN_BOTTOM_IMG = "images/alien_bottom.png";
const string BOSS_IMG = "images/mothership.png";
const string BACKGROUND_IMG = "images/background.png";   // optional

// player
const Vector2f PLAYER_SIZE(50, 30);
const float PLAYER_Y = 545;
const float PLAYER_SPEED = 400;          // pixels per second
const float PLAYER_BULLET_SPEED = 0.6f;  // pixels per millisecond (SFPhysics velocity unit)
const int START_LIVES = 3;
const float INVULN_SECONDS = 1.5f;

// alien formation
const int ROWS = 5;
const int COLS = 11;
const Vector2f ALIEN_SIZE(32, 24);
const float SPACING_X = 50;
const float SPACING_Y = 40;
const float FORMATION_START_X = -600;    // starts off-screen to the left
const float FORMATION_TARGET_X = 134;    // slides in to here
const float FORMATION_START_Y = 80;
const float ENTER_SPEED = 250;
const float DROP_DISTANCE = 20;
const float BASE_ALIEN_SPEED = 40;
const float ALIEN_BULLET_SPEED = 0.25f;
const int MAX_ALIEN_BULLETS = 4;

// boss
const Vector2f BOSS_SIZE(160, 60);
const int BOSS_MAX_HP = 25;
const float BOSS_SPEED_X = 130;
const float BOSS_DESCENT = 10;           // pixels per second downward
const float BOSS_FIRE_DELAY = 1.0f;
const float BOSS_BULLET_SPEED = 0.28f;
const float BOSS_INTRO_SECONDS = 2.5f;
const int BOSS_BONUS = 1000;

const int ENEMY_BULLET_POOL = 14;
const Vector2f PARK_SPOT(-100, -100);    // where unused bullets wait

const bool DEBUG_BOUNDS = false;         // true = draw SFPhysics collision bounds

enum GameState { MENU, PLAYING, GAME_OVER, VICTORY };

// ------------------------------------------------------------ assets/helpers
Texture playerTex, alienTex[3], bossTex, backgroundTex;
bool hasBackground = false;
Font font;
bool hasFont = false;

SoundBuffer shootBuf, alienShootBuf, explosionBuf, playerHitBuf;
Sound shootSnd, alienShootSnd, explosionSnd, playerHitSnd;
bool shootOk = false, alienShootOk = false, explosionOk = false, playerHitOk = false;
Music music;
string currentTrack = "";

bool FileExists(const string& path) {
    ifstream f(path.c_str());
    return f.good();
}

void LoadTex(Texture& tex, string filename) {
    if (!tex.loadFromFile(filename)) {
        cerr << "Could not load image: " << filename << endl;
        cerr << "Check that the images folder is in the project folder." << endl;
        exit(1);
    }
}

// base = "audio/shoot" -> tries audio/shoot.ogg, .wav, then .mp3 (older SFML can't read .mp3,
// so the formats it can read are tried first). Each file that exists is tried until one works.
const string AUDIO_EXTS[3] = { ".ogg", ".wav", ".mp3" };

bool LoadSound(SoundBuffer& buf, Sound& snd, const string& base) {
    bool foundAny = false;
    for (int i = 0; i < 3; i++) {
        string file = base + AUDIO_EXTS[i];
        if (!FileExists(file)) continue;
        foundAny = true;
        if (buf.loadFromFile(file)) {
            snd.setBuffer(buf);
            return true;
        }
    }
    if (!foundAny) cerr << "No audio file found for " << base << " (.ogg/.wav/.mp3)" << endl;
    else cerr << "Could not decode any file for " << base
        << " (older SFML cannot read .mp3 - convert it to .ogg)" << endl;
    return false;
}

void PlaySfx(Sound& snd, bool ok) {
    if (ok) snd.play();
}

void PlayTrack(const string& name, bool loop) {
    if (name == currentTrack) return;
    currentTrack = name;
    music.stop();
    for (int i = 0; i < 3; i++) {
        string file = "audio/" + name + AUDIO_EXTS[i];
        if (FileExists(file) && music.openFromFile(file)) {
            music.setLoop(loop);
            music.play();
            return;
        }
    }
}

void LoadAssets() {
    LoadTex(playerTex, PLAYER_IMG);
    LoadTex(alienTex[0], ALIEN_TOP_IMG);
    LoadTex(alienTex[1], ALIEN_MID_IMG);
    LoadTex(alienTex[2], ALIEN_BOTTOM_IMG);
    LoadTex(bossTex, BOSS_IMG);
    hasBackground = backgroundTex.loadFromFile(BACKGROUND_IMG);

    hasFont = font.loadFromFile("arial.ttf") ||
        font.loadFromFile("C:/Windows/Fonts/arial.ttf");
    if (!hasFont) cerr << "Could not load arial.ttf - text will not be shown." << endl;

    shootOk = LoadSound(shootBuf, shootSnd, "audio/shoot");
    alienShootOk = LoadSound(alienShootBuf, alienShootSnd, "audio/alien_shoot");
    explosionOk = LoadSound(explosionBuf, explosionSnd, "audio/explosion");
    playerHitOk = LoadSound(playerHitBuf, playerHitSnd, "audio/player_hit");
}

void DrawText(RenderWindow& window, const string& str, int size, Color color,
    float x, float y, bool centered) {
    if (!hasFont) return;
    Text text(str, font, size);
    text.setFillColor(color);
    if (centered) {
        FloatRect bounds = text.getLocalBounds();
        text.setOrigin(bounds.left + bounds.width / 2, 0);
    }
    text.setPosition(x, y);
    window.draw(text);
}

float RandomFloat(float low, float high) {
    return low + (rand() / (float)RAND_MAX) * (high - low);
}

// ---------------------------------------------------------- game object types
// Subclassing the SFPhysics shapes lets us keep game data on the object itself.
// (SFPhysics gives the collision callback a PhysicsBody&, which we dynamic_cast back.)
class Alien : public PhysicsSprite {
public:
    int row = 0;
    bool alive = true;
};

class Bullet : public PhysicsRectangle {
public:
    bool active = false;
};

// ------------------------------------------------------------------- a round
// One full playthrough: the world and every object live here, so replaying
// is just making a new Level.
class Level {
public:
    World world;
    PhysicsSprite player;
    PhysicsSprite boss;
    PhysicsShapeList<Alien> aliens;
    PhysicsShapeList<Bullet> bullets;
    Bullet* playerBullet;
    Bullet* enemyBullets[ENEMY_BULLET_POOL];

    int score = 0;
    int lives = START_LIVES;
    float invuln = 0;

    // formation
    float formX = FORMATION_START_X;
    float formY = FORMATION_START_Y;
    int direction = 1;
    bool entering = true;
    float alienShootTimer = 1.5f;

    // boss
    bool bossPhase = false;
    int bossHP = BOSS_MAX_HP;
    int bossDirection = 1;
    float bossShootTimer = 1.5f;
    float bossIntro = 0;
    Vector2f bossCenter;

    // flags set inside collision callbacks, handled after the physics step
    bool playerWasHit = false;

    // result
    bool finished = false;
    bool won = false;
    string endReason = "";

    Level() : world(Vector2f(0, 0)) {   // no gravity in space
        world.setIgnoreMovement(true);   // check every pair, we move things by hand

        // player (static: we move it ourselves from the keyboard)
        player.setTexture(playerTex);
        player.setSize(PLAYER_SIZE);
        player.setCenter(Vector2f(WINDOW_WIDTH / 2, PLAYER_Y));
        player.setStatic(true);
        world.AddPhysicsBody(player);

        // aliens: 5 rows x 11 columns
        for (int r = 0; r < ROWS; r++) {
            for (int c = 0; c < COLS; c++) {
                Alien& alien = aliens.Create();
                int type = (r == 0) ? 0 : ((r <= 2) ? 1 : 2);   // 30 / 20 / 10 pts
                alien.row = r;
                alien.setTexture(alienTex[type]);
                alien.setSize(ALIEN_SIZE);
                alien.setCenter(AlienHome(r, c));
                alien.setStatic(true);
                world.AddPhysicsBody(alien);
            }
        }

        // bullets: pooled, always in the world, parked off-screen while unused
        playerBullet = &bullets.Create();
        SetupBullet(*playerBullet, Vector2f(4, 14), Color::White);
        playerBullet->onCollision = [this](PhysicsBodyCollisionResult& result) {
            OnPlayerBulletCollision(result);
            };
        for (int i = 0; i < ENEMY_BULLET_POOL; i++) {
            Bullet& b = bullets.Create();
            SetupBullet(b, Vector2f(6, 16), Color::Red);
            Bullet* ptr = &b;
            b.onCollision = [this, ptr](PhysicsBodyCollisionResult& result) {
                OnEnemyBulletCollision(*ptr, result);
                };
            enemyBullets[i] = ptr;
        }

        // boss is built now but only joins the world when the aliens are gone
        boss.setTexture(bossTex);
        boss.setSize(BOSS_SIZE);
        boss.setStatic(true);
    }

    // ---------------------------------------------------------------- setup
    Vector2f AlienHome(int r, int c) {
        return Vector2f(formX + c * SPACING_X + ALIEN_SIZE.x / 2,
            formY + r * SPACING_Y + ALIEN_SIZE.y / 2);
    }

    void SetupBullet(Bullet& b, Vector2f size, Color color) {
        b.setSize(size);
        b.setFillColor(color);
        b.setCenter(PARK_SPOT);
        b.active = false;
        world.AddPhysicsBody(b);
    }

    void FireBullet(Bullet& b, Vector2f center, Vector2f velocity, Color color) {
        b.active = true;
        b.setFillColor(color);
        b.setCenter(center);
        b.setVelocity(velocity);
    }

    void DeactivateBullet(Bullet& b) {
        b.active = false;
        b.setVelocity(Vector2f(0, 0));
        b.setCenter(PARK_SPOT);
    }

    int AliensAlive() {
        int count = 0;
        for (auto& a : aliens) {
            if (a.alive) count++;
        }
        return count;
    }

    int ActiveEnemyBullets() {
        int count = 0;
        for (int i = 0; i < ENEMY_BULLET_POOL; i++) {
            if (enemyBullets[i]->active) count++;
        }
        return count;
    }

    Bullet* FreeEnemyBullet() {
        for (int i = 0; i < ENEMY_BULLET_POOL; i++) {
            if (!enemyBullets[i]->active) return enemyBullets[i];
        }
        return nullptr;
    }

    // ----------------------------------------------------------- collisions
    int PointsForRow(int row) {
        if (row == 0) return 30;
        if (row <= 2) return 20;
        return 10;
    }

    void OnPlayerBulletCollision(PhysicsBodyCollisionResult& result) {
        if (!playerBullet->active) return;
        PhysicsBody* other = &result.object2;

        // hit an alien?
        Alien* alien = dynamic_cast<Alien*>(other);
        if (alien != nullptr) {
            if (!alien->alive) return;
            alien->alive = false;
            world.RemovePhysicsBody(*alien);
            score += PointsForRow(alien->row);
            DeactivateBullet(*playerBullet);
            PlaySfx(explosionSnd, explosionOk);
            return;
        }

        // hit the mothership?
        if (bossPhase && other == static_cast<PhysicsBody*>(&boss)) {
            bossHP--;
            DeactivateBullet(*playerBullet);
            if (bossHP <= 0) {
                score += BOSS_BONUS;
                PlaySfx(explosionSnd, explosionOk);
                Finish(true, "");
            }
            return;
        }

        // shot an enemy bullet out of the air
        Bullet* bullet = dynamic_cast<Bullet*>(other);
        if (bullet != nullptr && bullet->active) {
            DeactivateBullet(*bullet);
            DeactivateBullet(*playerBullet);
        }
    }

    void OnEnemyBulletCollision(Bullet& bullet, PhysicsBodyCollisionResult& result) {
        if (!bullet.active) return;
        if (&result.object2 == static_cast<PhysicsBody*>(&player)) {
            DeactivateBullet(bullet);
            playerWasHit = true;
        }
    }

    void Finish(bool didWin, const string& reason) {
        if (finished) return;
        finished = true;
        won = didWin;
        endReason = reason;
    }

    // --------------------------------------------------------------- update
    void Update(int deltaMS) {
        if (finished) return;
        float dt = deltaMS / 1000.0f;

        UpdatePlayer(dt);
        if (!bossPhase) UpdateAliens(dt);
        else UpdateBoss(dt);

        world.UpdatePhysics(deltaMS, PHYSICS_TICK_MS);

        CleanUpBullets();
        HandlePlayerHit();

        // formation cleared -> mothership
        if (!bossPhase && !finished && AliensAlive() == 0) StartBoss();
    }

    void UpdatePlayer(float dt) {
        float move = 0;
        if (Keyboard::isKeyPressed(Keyboard::Left)) move -= 1;
        if (Keyboard::isKeyPressed(Keyboard::Right)) move += 1;

        float x = player.getCenter().x + move * PLAYER_SPEED * dt;
        float minX = PLAYER_SIZE.x / 2;
        float maxX = WINDOW_WIDTH - PLAYER_SIZE.x / 2;
        if (x < minX) x = minX;
        if (x > maxX) x = maxX;
        player.setCenter(Vector2f(x, PLAYER_Y));

        if (Keyboard::isKeyPressed(Keyboard::Space) && !playerBullet->active) {
            FireBullet(*playerBullet, Vector2f(x, PLAYER_Y - PLAYER_SIZE.y / 2 - 8),
                Vector2f(0, -PLAYER_BULLET_SPEED), Color::White);
            PlaySfx(shootSnd, shootOk);
        }

        if (invuln > 0) invuln -= dt;
    }

    void UpdateAliens(float dt) {
        int alive = AliensAlive();

        if (entering) {
            formX += ENTER_SPEED * dt;
            if (formX >= FORMATION_TARGET_X) {
                formX = FORMATION_TARGET_X;
                entering = false;
            }
            PlaceAliens();
            return;
        }

        // march sideways, faster as aliens die
        float speed = BASE_ALIEN_SPEED + (ROWS * COLS - alive) * 4;
        formX += direction * speed * dt;
        PlaceAliens();

        // bounce off the screen edges and drop down
        float left = 1000, right = -1000, bottom = -1000;
        int i = 0;
        for (auto& a : aliens) {
            if (a.alive) {
                Vector2f c = a.getCenter();
                if (c.x - ALIEN_SIZE.x / 2 < left) left = c.x - ALIEN_SIZE.x / 2;
                if (c.x + ALIEN_SIZE.x / 2 > right) right = c.x + ALIEN_SIZE.x / 2;
                if (c.y + ALIEN_SIZE.y / 2 > bottom) bottom = c.y + ALIEN_SIZE.y / 2;
            }
            i++;
        }
        if ((direction > 0 && right >= WINDOW_WIDTH - 10) ||
            (direction < 0 && left <= 10)) {
            direction = -direction;
            formY += DROP_DISTANCE;
            bottom += DROP_DISTANCE;
            PlaceAliens();
        }

        // aliens reached the cannon
        if (bottom >= PLAYER_Y - PLAYER_SIZE.y / 2) {
            Finish(false, "The aliens reached your cannon!");
            return;
        }

        // a random column fires from its lowest living alien
        alienShootTimer -= dt;
        if (alienShootTimer <= 0) {
            alienShootTimer = RandomFloat(0.5f, 1.2f);
            if (ActiveEnemyBullets() < MAX_ALIEN_BULLETS) AlienShoot();
        }
    }

    void PlaceAliens() {
        int index = 0;
        for (auto& a : aliens) {
            int r = index / COLS;
            int c = index % COLS;
            if (a.alive) a.setCenter(AlienHome(r, c));
            index++;
        }
    }

    void AlienShoot() {
        Alien* grid[ROWS][COLS];
        int index = 0;
        for (auto& a : aliens) {
            grid[index / COLS][index % COLS] = &a;
            index++;
        }

        int columns[COLS];
        int count = 0;
        for (int c = 0; c < COLS; c++) {
            for (int r = 0; r < ROWS; r++) {
                if (grid[r][c]->alive) {
                    columns[count] = c;
                    count++;
                    break;
                }
            }
        }
        if (count == 0) return;

        int c = columns[rand() % count];
        for (int r = ROWS - 1; r >= 0; r--) {
            if (!grid[r][c]->alive) continue;
            Bullet* b = FreeEnemyBullet();
            if (b == nullptr) return;
            Vector2f pos = grid[r][c]->getCenter();
            FireBullet(*b, Vector2f(pos.x, pos.y + ALIEN_SIZE.y / 2 + 8),
                Vector2f(0, ALIEN_BULLET_SPEED), Color::Red);
            PlaySfx(alienShootSnd, alienShootOk);
            return;
        }
    }

    // ----------------------------------------------------------------- boss
    void StartBoss() {
        bossPhase = true;
        bossHP = BOSS_MAX_HP;
        bossDirection = 1;
        bossShootTimer = 1.5f;
        bossIntro = BOSS_INTRO_SECONDS;
        bossCenter = Vector2f(WINDOW_WIDTH / 2, 20 + BOSS_SIZE.y / 2);
        boss.setCenter(bossCenter);
        world.AddPhysicsBody(boss);

        DeactivateBullet(*playerBullet);
        for (int i = 0; i < ENEMY_BULLET_POOL; i++) DeactivateBullet(*enemyBullets[i]);
    }

    void UpdateBoss(float dt) {
        if (bossIntro > 0) {
            bossIntro -= dt;
            return;
        }

        // sweep side to side while creeping downward
        bossCenter.x += bossDirection * BOSS_SPEED_X * dt;
        bossCenter.y += BOSS_DESCENT * dt;
        if (bossCenter.x - BOSS_SIZE.x / 2 <= 0) bossDirection = 1;
        if (bossCenter.x + BOSS_SIZE.x / 2 >= WINDOW_WIDTH) bossDirection = -1;
        boss.setCenter(bossCenter);

        // mothership reached the bottom
        if (bossCenter.y + BOSS_SIZE.y / 2 >= PLAYER_Y - PLAYER_SIZE.y / 2) {
            Finish(false, "The mothership crushed your cannon!");
            return;
        }

        // three-bullet spread
        bossShootTimer -= dt;
        if (bossShootTimer <= 0) {
            bossShootTimer = BOSS_FIRE_DELAY;
            float spread[3] = { -0.12f, 0.0f, 0.12f };
            for (int i = 0; i < 3; i++) {
                Bullet* b = FreeEnemyBullet();
                if (b == nullptr) break;
                FireBullet(*b, Vector2f(bossCenter.x, bossCenter.y + BOSS_SIZE.y / 2 + 8),
                    Vector2f(spread[i], BOSS_BULLET_SPEED), Color(255, 140, 0));
            }
            PlaySfx(alienShootSnd, alienShootOk);
        }
    }

    // -------------------------------------------------------------- cleanup
    void CleanUpBullets() {
        for (auto& b : bullets) {
            if (!b.active) {
                // a collision can leave a nudged velocity on a parked bullet
                b.setVelocity(Vector2f(0, 0));
                b.setCenter(PARK_SPOT);
            }
            else {
                Vector2f c = b.getCenter();
                if (c.y < -20 || c.y > WINDOW_HEIGHT + 20 || c.x < -20 || c.x > WINDOW_WIDTH + 20) {
                    DeactivateBullet(b);
                }
            }
        }
    }

    void HandlePlayerHit() {
        if (!playerWasHit) return;
        playerWasHit = false;
        PlaySfx(playerHitSnd, playerHitOk);

        if (bossPhase) {
            // boss fight: no extra lives, one hit and it's over
            Finish(false, "The mothership got you!");
        }
        else if (invuln <= 0) {
            lives--;
            invuln = INVULN_SECONDS;
            if (lives <= 0) Finish(false, "You ran out of lives!");
        }
    }

    // ----------------------------------------------------------------- draw
    void Draw(RenderWindow& window) {
        // blink while invulnerable
        bool blinkOff = (invuln > 0) && (((int)(invuln * 10)) % 2 == 0);
        if (!blinkOff) window.draw(player);

        if (!bossPhase) {
            for (auto& a : aliens) {
                if (a.alive) window.draw(a);
            }
        }
        else {
            window.draw(boss);

            // boss health bar
            RectangleShape back(Vector2f(400, 12));
            back.setPosition(WINDOW_WIDTH / 2 - 200, 4);
            back.setFillColor(Color(70, 0, 0));
            RectangleShape fill(Vector2f(400.0f * bossHP / BOSS_MAX_HP, 12));
            fill.setPosition(back.getPosition());
            fill.setFillColor(Color::Red);
            window.draw(back);
            window.draw(fill);

            if (bossIntro > 0) {
                DrawText(window, "WARNING: MOTHERSHIP APPROACHING", 28, Color::Red,
                    WINDOW_WIDTH / 2, 250, true);
            }
            DrawText(window, "No extra lives - dodge everything!", 18, Color(255, 180, 0),
                WINDOW_WIDTH / 2, 572, true);
        }

        for (auto& b : bullets) {
            if (b.active) window.draw(b);
        }

        DrawText(window, "SCORE: " + to_string(score), 22, Color::White, 12, 28, false);
        if (!bossPhase) {
            DrawText(window, "LIVES: " + to_string(lives), 22, Color::White,
                WINDOW_WIDTH - 130, 28, false);
        }

        if (DEBUG_BOUNDS) world.VisualizeAllBounds(window);
    }
};

// -------------------------------------------------------------------- main
int main() {
    srand((unsigned int)time(nullptr));

    RenderWindow window(VideoMode(WINDOW_WIDTH, WINDOW_HEIGHT), "Space Invaders");
    window.setFramerateLimit(60);

    LoadAssets();
    Sprite background;
    if (hasBackground) {
        background.setTexture(backgroundTex);
        background.setScale(WINDOW_WIDTH / (float)backgroundTex.getSize().x,
            WINDOW_HEIGHT / (float)backgroundTex.getSize().y);
    }

    GameState state = MENU;
    unique_ptr<Level> level;
    PlayTrack("menu", true);

    Clock clock;
    Time lastTime(clock.getElapsedTime());

    while (window.isOpen()) {
        // ---- input events
        Event event;
        while (window.pollEvent(event)) {
            if (event.type == Event::Closed) window.close();
            if (event.type != Event::KeyPressed) continue;

            Keyboard::Key key = event.key.code;
            if (state == MENU) {
                if (key == Keyboard::Return) {
                    level.reset(new Level());
                    state = PLAYING;
                    PlayTrack("game", true);
                }
                if (key == Keyboard::Escape) window.close();
            }
            else if (state == PLAYING) {
                if (key == Keyboard::Escape) {
                    state = MENU;
                    PlayTrack("menu", true);
                }
            }
            else {   // GAME_OVER or VICTORY
                if (key == Keyboard::R) {
                    level.reset(new Level());
                    state = PLAYING;
                    PlayTrack("game", true);
                }
                if (key == Keyboard::M) {
                    state = MENU;
                    PlayTrack("menu", true);
                }
                if (key == Keyboard::Q || key == Keyboard::Escape) window.close();
            }
        }

        // ---- update
        Time currentTime(clock.getElapsedTime());
        Time deltaTime(currentTime - lastTime);
        int deltaTimeMS(deltaTime.asMilliseconds());
        if (deltaTimeMS > 0) {
            lastTime = currentTime;
            if (deltaTimeMS > 50) deltaTimeMS = 50;   // avoid huge jumps after a hiccup

            if (state == PLAYING) {
                level->Update(deltaTimeMS);
                if (level->finished) {
                    if (level->won) {
                        state = VICTORY;
                        PlayTrack("victory", false);
                    }
                    else {
                        state = GAME_OVER;
                        PlayTrack("gameover", false);
                    }
                }
            }
        }

        // ---- draw
        window.clear(Color(5, 5, 20));
        if (hasBackground) window.draw(background);

        if (state == MENU) {
            DrawText(window, "SPACE INVADERS", 56, Color::Green, WINDOW_WIDTH / 2, 150, true);
            DrawText(window, "Arrow keys: move     Space: shoot", 22, Color::White, WINDOW_WIDTH / 2, 270, true);
            DrawText(window, "Press ENTER to start", 28, Color::Yellow, WINDOW_WIDTH / 2, 340, true);
            DrawText(window, "Press ESC to quit", 22, Color(180, 180, 180), WINDOW_WIDTH / 2, 390, true);
        }
        else if (state == PLAYING) {
            level->Draw(window);
        }
        else if (state == GAME_OVER) {
            DrawText(window, "GAME OVER", 56, Color::Red, WINDOW_WIDTH / 2, 150, true);
            DrawText(window, level->endReason, 24, Color::White, WINDOW_WIDTH / 2, 240, true);
            DrawText(window, "Final score: " + to_string(level->score), 28, Color::Yellow, WINDOW_WIDTH / 2, 290, true);
            DrawText(window, "R - Replay     M - Menu     Q - Quit", 24, Color::White, WINDOW_WIDTH / 2, 370, true);
        }
        else if (state == VICTORY) {
            DrawText(window, "VICTORY!", 56, Color::Green, WINDOW_WIDTH / 2, 150, true);
            DrawText(window, "The mothership has been destroyed.", 24, Color::White, WINDOW_WIDTH / 2, 240, true);
            DrawText(window, "Final score: " + to_string(level->score), 28, Color::Yellow, WINDOW_WIDTH / 2, 290, true);
            DrawText(window, "R - Replay     M - Menu     Q - Quit", 24, Color::White, WINDOW_WIDTH / 2, 370, true);
        }
        window.display();
    }

    return 0;
}