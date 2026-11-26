#include <raylib.h>
#include <vector>
#include <string>
#include <algorithm>
#include <fstream>
#include <cmath>
#include <cstdlib> // For rand()
#include <ctime>   // For time()
#include "Node.h"
#include "Graph.h"
#include "Bot.h"
#include "Sounds.h"

const int SCREEN_W = 1320;   // Game layout size (all positions use these coordinates)
const int SCREEN_H = 880;
const int RENDER_SCALE = 2;  // Draw at 2x so the game is sharp on Retina / high-DPI screens
const char* SAVE_FILE = "hacker_escape_save.txt";

// --- TOOLS ---
const float EMP_DURATION = 3.0f;   // Seconds bots stay frozen
const int EMP_RANGE = 2;           // Hops from the player
const float DECOY_DURATION = 5.0f; // Seconds a decoy lasts
const int MAX_CHARGES = 3;         // Max charges per tool

// --- COLOUR PALETTE ---
// One consistent scheme: cyan = where you can go, amber = you and the key,
// rose = firewall/locked, emerald = exit, violet = data caches.
const Color COL_BG_TOP      = GetColor(0x0E1629FF);
const Color COL_BG_BOTTOM   = GetColor(0x070B16FF);
const Color COL_GRID        = {148, 163, 184, 12};
const Color COL_PANEL       = {15, 23, 42, 235};
const Color COL_PANEL_EDGE  = GetColor(0x1E3A5FFF);
const Color COL_TEXT        = GetColor(0xE2E8F0FF);
const Color COL_MUTED       = GetColor(0x94A3B8FF);
const Color COL_ACCENT      = GetColor(0x22D3EEFF); // Moves you can make
const Color COL_PLAYER      = GetColor(0xFBBF24FF);
const Color COL_NODE        = GetColor(0x1E293BFF);
const Color COL_NODE_EDGE   = GetColor(0x475569FF);
const Color COL_VISITED     = GetColor(0x1D3557FF);
const Color COL_VISITED_EDGE= GetColor(0x60A5FAFF);
const Color COL_KEY         = GetColor(0xFACC15FF);
const Color COL_FIREWALL    = GetColor(0xF43F5EFF);
const Color COL_FIREWALL_BG = GetColor(0x4C0519FF);
const Color COL_EXIT        = GetColor(0x34D399FF);
const Color COL_EXIT_BG     = GetColor(0x064E3BFF);
const Color COL_CACHE       = GetColor(0xA78BFAFF);
const Color COL_CACHE_BG    = GetColor(0x3B0764FF);
const Color COL_EDGE        = GetColor(0x334155FF);
const Color COL_BOT_PATROL  = GetColor(0xFB923CFF);
const Color COL_BOT_CHASE   = GetColor(0xEF4444FF);
const Color COL_BOT_FROZEN  = GetColor(0x7DD3FCFF);
const Color COL_DECOY       = GetColor(0xF472B6FF);
const Color COL_SUCCESS     = GetColor(0x4ADE80FF);
const Color COL_DANGER      = GetColor(0xF87171FF);

// --- DIFFICULTY SCALING ---
// Each level makes the network bigger, adds bots, speeds them up and widens their vision.
struct LevelConfig {
    int mazeCols;       // Columns between the firewall and the exit
    int maxMazeSize;    // Max nodes per maze column
    int numBots;
    float botInterval;  // Seconds between bot steps
    int detectionRange; // Hops within which a bot spots the player
    int numCaches;      // Data caches that refill tools
};

LevelConfig GetLevelConfig(int level) {
    LevelConfig c;
    c.mazeCols = std::min(2 + (level - 1) / 2, 5);
    c.maxMazeSize = std::min(5 + level / 3, 6);
    c.numBots = level <= 2 ? 1 : (level <= 5 ? 2 : 3);
    c.botInterval = std::max(0.6f, 1.5f - 0.1f * (level - 1));
    c.detectionRange = level < 4 ? 2 : 3;
    c.numCaches = level <= 2 ? 1 : 2;
    return c;
}

int LoadBestLevel() {
    std::ifstream f(SAVE_FILE);
    int best = 0;
    if (f >> best) return best;
    return 0;
}

void SaveBestLevel(int best) {
    std::ofstream f(SAVE_FILE);
    f << best;
}

// --- TEXT (Poppins) ---
Font fontRegular;
Font fontBold;

Font LoadGameFont(const char* file) {
    // Look next to the executable first, then in the current folder
    std::string paths[] = {std::string(GetApplicationDirectory()) + "fonts/" + file, std::string("fonts/") + file};
    for (const std::string& p : paths) {
        if (FileExists(p.c_str())) {
            // Load large and use mipmaps so text stays sharp at every size
            Font f = LoadFontEx(p.c_str(), 128, nullptr, 0);
            GenTextureMipmaps(&f.texture);
            SetTextureFilter(f.texture, TEXTURE_FILTER_TRILINEAR);
            return f;
        }
    }
    return GetFontDefault();
}

Vector2 MeasureUI(const std::string& text, float size, bool bold = false) {
    return MeasureTextEx(bold ? fontBold : fontRegular, text.c_str(), size, 0.5f);
}

void DrawUI(const std::string& text, float x, float y, float size, Color color, bool bold = false) {
    DrawTextEx(bold ? fontBold : fontRegular, text.c_str(), {x, y}, size, 0.5f, color);
}

void DrawUICentered(const std::string& text, float centerX, float y, float size, Color color, bool bold = false) {
    DrawUI(text, centerX - MeasureUI(text, size, bold).x / 2, y, size, color, bold);
}

void DrawUIRight(const std::string& text, float rightX, float y, float size, Color color, bool bold = false) {
    DrawUI(text, rightX - MeasureUI(text, size, bold).x, y, size, color, bold);
}

// Soft halo behind a circle
void DrawGlow(Vector2 center, float radius, Color color, float strength) {
    for (int i = 1; i <= 4; i++) {
        DrawCircleV(center, radius + i * 5.0f, Fade(color, 0.07f * strength));
    }
}

// Small rounded label used for bot and decoy status
void DrawTag(const std::string& text, float x, float y, Color color) {
    Vector2 dim = MeasureUI(text, 13, true);
    DrawRectangleRounded({x - 6, y - 2, dim.x + 12, dim.y + 4}, 0.5f, 6, COL_PANEL);
    DrawRectangleRoundedLinesEx({x - 6, y - 2, dim.x + 12, dim.y + 4}, 0.5f, 6, 1.0f, color);
    DrawUI(text, x, y, 13, color, true);
}

// Pick a node index in the next column at roughly the same height as index `i`,
// so connections stay short and don't cut across the screen.
int NearIndex(int i, int fromSize, int toSize) {
    if (fromSize == 1) return rand() % toSize; // Single nodes (Gateway, Firewall) can fan out anywhere
    float rel = i / (float)(fromSize - 1);
    int center = (int)roundf(rel * (toSize - 1));
    int j = center + (rand() % 3 - 1);
    return std::max(0, std::min(toSize - 1, j));
}

// Procedural Map Generator
void InitGame(NetworkGraph*& network, std::vector<AntivirusBot>& bots, int level) {
    delete network;
    network = new NetworkGraph();
    bots.clear();

    LevelConfig cfg = GetLevelConfig(level);

    // --- STEP 1: DEFINE THE COLUMNS (LAYERS) ---
    // Gateway | Key column | Firewall | maze columns... | Exit
    std::vector<int> colSizes = {1, 4, 1};
    for (int i = 0; i < cfg.mazeCols; i++) {
        colSizes.push_back(4 + rand() % (cfg.maxMazeSize - 3));
    }
    colSizes.push_back(1);

    int numCols = colSizes.size();
    int firstMaze = 3;
    int lastMaze = numCols - 2;
    std::vector<std::vector<Node*>> layers(numCols);

    int nextId = 0;

    // Cyberpunk name pools for random generation
    const char* prefix[] = {"Proxy", "Router", "Relay", "Switch", "Data", "Node"};
    const char* suffix[] = {"Alpha", "Beta", "Core", "Null", "Void", "Sec"};

    // Nodes live between the HUD (top) and the console (bottom)
    const float top = 100.0f;
    const float bottom = 790.0f;

    // --- STEP 2: SPAWN NODES WITH RANDOM JITTER ---
    for (int col = 0; col < numCols; col++) {
        int nodesInCol = colSizes[col];
        int colX = 100 + col * ((SCREEN_W - 250) / (numCols - 1));
        float spacingY = (bottom - top) / (nodesInCol + 1);
        int jitter = std::max(1, (int)(spacingY / 6)); // Small enough that nodes never overlap

        for (int i = 0; i < nodesInCol; i++) {
            int posY = (int)(top + spacingY * (i + 1)) + (rand() % (2 * jitter + 1) - jitter);

            std::string name = std::string(prefix[rand() % 6]) + " " + std::string(suffix[rand() % 6]);
            bool isFirewall = false;

            // Force strict puzzle logic based on the column
            if (col == 0) name = "Gateway";
            else if (col == 2) { name = "Firewall"; isFirewall = true; }
            else if (col == numCols - 1) name = "Exit Node";

            network->addNode(nextId, name, {(float)colX, (float)posY}, isFirewall, false);
            layers[col].push_back(network->nodes.back());
            nextId++;
        }
    }

    // --- STEP 3: INJECT THE KEY ---
    int keyNodeIndex = rand() % colSizes[1];
    layers[1][keyNodeIndex]->hasCredentials = true;
    layers[1][keyNodeIndex]->name = "Key Server";

    // --- STEP 4: FORWARD STITCHING (Guarantee a path) ---
    for (int col = 0; col < numCols - 1; col++) {
        bool lockEdge = (col == 1); // Edges hitting the Firewall (Col 2) are locked
        int fromSize = layers[col].size();
        int toSize = layers[col + 1].size();

        for (int i = 0; i < fromSize; i++) {
            Node* n1 = layers[col][i];
            Node* n2 = layers[col + 1][NearIndex(i, fromSize, toSize)];
            network->addEdge(n1->id, n2->id, lockEdge);

            // Extra forward routes inside the maze give the player choices
            if (col >= firstMaze && col < lastMaze && rand() % 100 < 30) {
                Node* n3 = layers[col + 1][NearIndex(i, fromSize, toSize)];
                network->addEdge(n1->id, n3->id);
            }
        }

        // Anti-Orphan Check: Ensure every node in the next column has at least one incoming wire
        for (int j = 0; j < toSize; j++) {
            Node* n2 = layers[col + 1][j];
            bool hasIncoming = false;
            for (Edge* e : n2->neighbors) {
                for (Node* prev : layers[col]) if (e->target == prev) hasIncoming = true;
            }
            if (!hasIncoming) {
                Node* n1 = layers[col][toSize == 1 ? 0 : NearIndex(j, toSize, fromSize)];
                network->addEdge(n1->id, n2->id, lockEdge);
            }
        }
    }

    // --- STEP 5: CROSS-LINKING (Create Loops/Jukes) between neighbours in the same column ---
    for (int col = firstMaze; col <= lastMaze; col++) {
        for (size_t i = 0; i + 1 < layers[col].size(); i++) {
            if (rand() % 100 < 40) {
                network->addEdge(layers[col][i]->id, layers[col][i + 1]->id);
            }
        }
    }

    // --- STEP 6: SPAWN BOTS ---
    // The first bot guards the exit; extra bots patrol the back half of the maze.
    bots.push_back(AntivirusBot(layers[numCols - 1][0], cfg.botInterval, cfg.detectionRange));

    std::vector<Node*> spawnPoints;
    for (int col = firstMaze + cfg.mazeCols / 2; col <= lastMaze; col++) {
        for (Node* n : layers[col]) spawnPoints.push_back(n);
    }
    for (int i = (int)spawnPoints.size() - 1; i > 0; i--) {
        std::swap(spawnPoints[i], spawnPoints[rand() % (i + 1)]);
    }
    for (int i = 1; i < cfg.numBots && i - 1 < (int)spawnPoints.size(); i++) {
        bots.push_back(AntivirusBot(spawnPoints[i - 1], cfg.botInterval, cfg.detectionRange));
    }

    // --- STEP 7: HIDE DATA CACHES in the maze (never under a bot) ---
    std::vector<Node*> cacheSpots;
    for (int col = firstMaze; col <= lastMaze; col++) {
        for (Node* n : layers[col]) {
            bool hasBot = false;
            for (auto& b : bots) if (b.currentNode == n) hasBot = true;
            if (!hasBot) cacheSpots.push_back(n);
        }
    }
    for (int i = 0; i < cfg.numCaches && !cacheSpots.empty(); i++) {
        int pick = rand() % cacheSpots.size();
        cacheSpots[pick]->hasCache = true;
        cacheSpots[pick]->name = "Data Cache";
        cacheSpots.erase(cacheSpots.begin() + pick);
    }

    network->consoleLog = TextFormat(
        "Level %d: Pick up the key, unlock the firewall, then reach the exit. Avoid the bots!", level);
}

enum class GameScreen { Menu, HowTo, Playing };

// A clickable rounded button (immediate mode). Returns true on the frame it is clicked.
bool DrawButton(Rectangle r, const std::string& text, Vector2 mouse, bool primary) {
    bool hover = CheckCollisionPointRec(mouse, r);
    Color fill = primary ? (hover ? COL_ACCENT : Fade(COL_ACCENT, 0.85f)) : (hover ? COL_PANEL_EDGE : COL_PANEL);
    Color textColor = primary ? COL_BG_BOTTOM : (hover ? WHITE : COL_TEXT);
    if (hover) DrawRectangleRounded({r.x - 5, r.y - 5, r.width + 10, r.height + 10}, 0.5f, 10, Fade(COL_ACCENT, 0.15f));
    DrawRectangleRounded(r, 0.45f, 10, fill);
    DrawRectangleRoundedLinesEx(r, 0.45f, 10, 1.5f, primary ? COL_ACCENT : COL_PANEL_EDGE);
    DrawUICentered(text, r.x + r.width / 2, r.y + r.height / 2 - 13, 22, textColor, true);
    return hover && IsMouseButtonReleased(MOUSE_BUTTON_LEFT);
}

// Row of coloured dots explaining what each colour means
void DrawLegend(float y) {
    struct LegendItem { Color color; const char* text; bool ring; };
    LegendItem legend[] = {
        {COL_PLAYER, "You", false}, {COL_ACCENT, "Can move here", true}, {COL_VISITED_EDGE, "Visited", false},
        {COL_KEY, "Key", false}, {COL_FIREWALL, "Firewall / locked", false}, {COL_EXIT, "Exit", false},
        {COL_CACHE, "Data Cache (+1 tool)", false}, {COL_BOT_PATROL, "Bot", false}, {COL_BOT_CHASE, "Bot chasing you", false},
    };
    float legendW = 0;
    for (auto& item : legend) legendW += 22 + MeasureUI(item.text, 13).x + 22;
    float lx = SCREEN_W / 2.0f - legendW / 2;
    for (auto& item : legend) {
        if (item.ring) DrawRing({lx + 7, y + 9}, 4.5f, 7.0f, 0, 360, 24, item.color);
        else DrawCircleV({lx + 7, y + 9}, 6.5f, item.color);
        DrawUI(item.text, lx + 20, y, 13, COL_MUTED);
        lx += 22 + MeasureUI(item.text, 13).x + 22;
    }
}

int main() {
    // Seed the random number generator so it's different every single launch
    srand(time(NULL));

    // HIGHDPI keeps window sizes in logical points on Retina screens (needed for SetWindowSize on macOS)
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIGHDPI | FLAG_MSAA_4X_HINT);
    SetTraceLogLevel(LOG_WARNING); // Only print real problems to the terminal
    InitWindow(SCREEN_W, SCREEN_H, "Hacker Escape");
    SetTargetFPS(60);
    SetExitKey(KEY_NULL); // Esc opens the menu instead of closing the game

    InitAudioDevice();
    GameSounds sfx;
    sfx.load();

    fontRegular = LoadGameFont("Poppins-Regular.ttf");
    fontBold = LoadGameFont("Poppins-SemiBold.ttf");

    // The game is drawn onto a canvas at 2x resolution and scaled to fit the window,
    // so it is sharp on Retina screens and still fits any window size or fullscreen.
    RenderTexture2D canvas = LoadRenderTexture(SCREEN_W * RENDER_SCALE, SCREEN_H * RENDER_SCALE);
    SetTextureFilter(canvas.texture, TEXTURE_FILTER_BILINEAR);
    Camera2D canvasCamera = {};
    canvasCamera.zoom = (float)RENDER_SCALE;

    // Shrink the starting window if the monitor is smaller than the game
    int monitor = GetCurrentMonitor();
    float fit = std::min(1.0f, std::min(GetMonitorWidth(monitor) * 0.95f / SCREEN_W,
                                        GetMonitorHeight(monitor) * 0.88f / SCREEN_H));
    if (fit < 1.0f) {
        int w = (int)(SCREEN_W * fit), h = (int)(SCREEN_H * fit);
        SetWindowSize(w, h);
        SetWindowPosition((GetMonitorWidth(monitor) - w) / 2, (GetMonitorHeight(monitor) - h) / 2);
    }

    GameScreen screen = GameScreen::Menu;
    bool runInProgress = false; // A game was started and can be resumed from the menu
    bool quitRequested = false;

    int level = 1;
    int bestLevel = LoadBestLevel();

    // Tool charges carry over between levels; retrying a level restores what you started it with
    int empCharges = 1, decoyCharges = 1;
    int levelStartEmp = 1, levelStartDecoy = 1;

    NetworkGraph* network = nullptr;
    std::vector<AntivirusBot> bots;

    Node* decoyNode = nullptr;
    float decoyTimer = 0.0f;
    float empEffect = 0.0f;      // Visual pulse after firing an EMP

    // Smooth movement for the player token
    const float PLAYER_ANIM_TIME = 0.18f;
    Vector2 playerFrom = {0, 0};
    float playerAnimT = 1.0f;

    auto resetLevelState = [&]() {
        decoyNode = nullptr;
        decoyTimer = 0.0f;
        empEffect = 0.0f;
        playerAnimT = 1.0f;
    };

    auto startLevel = [&](bool advance) {
        if (advance) {
            level++;
            levelStartEmp = empCharges;
            levelStartDecoy = decoyCharges;
        } else {
            empCharges = levelStartEmp;
            decoyCharges = levelStartDecoy;
        }
        InitGame(network, bots, level);
        resetLevelState();
    };

    auto newGame = [&]() {
        level = 1;
        empCharges = decoyCharges = levelStartEmp = levelStartDecoy = 1;
        InitGame(network, bots, level);
        resetLevelState();
        runInProgress = true;
        screen = GameScreen::Playing;
    };

    InitGame(network, bots, level); // Shown behind the start menu

    auto nodeAt = [&](Vector2 p) -> Node* {
        for (Node* node : network->nodes) {
            if (CheckCollisionPointCircle(p, node->position, 28.0f)) return node;
        }
        return nullptr;
    };

    auto playerDrawPos = [&]() -> Vector2 {
        float t = playerAnimT;
        float e = t * t * (3.0f - 2.0f * t);
        Vector2 to = network->playerNode->position;
        return {playerFrom.x + (to.x - playerFrom.x) * e, playerFrom.y + (to.y - playerFrom.y) * e};
    };

    while (!WindowShouldClose() && !quitRequested) {
        float deltaTime = GetFrameTime();

        // Letterbox the canvas into the window and map the mouse back to game coordinates
        float scale = std::min(GetScreenWidth() / (float)SCREEN_W, GetScreenHeight() / (float)SCREEN_H);
        float offsetX = (GetScreenWidth() - SCREEN_W * scale) / 2.0f;
        float offsetY = (GetScreenHeight() - SCREEN_H * scale) / 2.0f;
        SetMouseOffset((int)-offsetX, (int)-offsetY);
        SetMouseScale(1.0f / scale, 1.0f / scale);
        Vector2 mousePos = GetMousePosition();

        if (IsKeyPressed(KEY_F11)) ToggleFullscreen();
        if (IsKeyPressed(KEY_M)) sfx.muted = !sfx.muted;

        // ===================== UPDATE =====================
        if (screen == GameScreen::Menu) {
            if (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE)) {
                sfx.play(sfx.click);
                if (runInProgress) screen = GameScreen::Playing;
                else newGame();
            } else if (IsKeyPressed(KEY_ESCAPE)) {
                quitRequested = true;
            }
        } else if (screen == GameScreen::HowTo) {
            if (IsKeyPressed(KEY_ESCAPE) || IsKeyPressed(KEY_BACKSPACE)) {
                sfx.play(sfx.click);
                screen = GameScreen::Menu;
            }
        } else if (IsKeyPressed(KEY_ESCAPE)) {
            sfx.play(sfx.click);
            screen = GameScreen::Menu; // Pauses the game
        } else {
            if (IsKeyPressed(KEY_R)) startLevel(false); // New random map, same level
            if (network->gameWon && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE))) startLevel(true);

            if (!network->gameOver && !network->gameWon) {

                // --- Left click: move to a connected node ---
                if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                    Node* clicked = nodeAt(mousePos);
                    if (clicked && clicked != network->playerNode) {
                        MoveCheck check = network->checkMove(clicked);
                        if (check == MoveCheck::NotConnected) {
                            network->consoleLog = "You can only move to the glowing nodes - they are connected to yours.";
                            sfx.play(sfx.invalid);
                        } else if (check == MoveCheck::LockedNoKey) {
                            network->consoleLog = "This connection is locked. Find the Key Server first.";
                            sfx.play(sfx.invalid);
                        } else {
                            bool wasLocked = false;
                            for (Edge* e : network->playerNode->neighbors) if (e->target == clicked) wasLocked = e->locked;
                            bool hadKey = network->hasCredentialsCollected;
                            Vector2 from = playerDrawPos();

                            if (network->movePlayer(clicked)) {
                                playerFrom = from;
                                playerAnimT = 0.0f;
                                const Sound* sound = &sfx.move;
                                if (wasLocked) sound = &sfx.unlock;
                                if (!hadKey && network->hasCredentialsCollected) sound = &sfx.key;

                                if (clicked->hasCache) {
                                    clicked->hasCache = false;
                                    bool giveEmp = (rand() % 2 == 0);
                                    if (empCharges >= MAX_CHARGES) giveEmp = false;
                                    if (decoyCharges >= MAX_CHARGES) giveEmp = true;
                                    if (empCharges >= MAX_CHARGES && decoyCharges >= MAX_CHARGES) {
                                        network->consoleLog = "Data Cache found, but your tools are already full.";
                                    } else if (giveEmp) {
                                        empCharges++;
                                        network->consoleLog = "Data Cache found: +1 EMP!";
                                        sound = &sfx.cache;
                                    } else {
                                        decoyCharges++;
                                        network->consoleLog = "Data Cache found: +1 Decoy!";
                                        sound = &sfx.cache;
                                    }
                                }
                                for (auto& bot : bots) {
                                    if (network->playerNode == bot.currentNode) {
                                        // Walking into the bot is a loss, even on the Exit Node
                                        network->gameOver = true;
                                        network->gameWon = false;
                                        network->consoleLog = "You moved onto a bot and got caught.";
                                    }
                                }
                                if (network->gameOver) sound = &sfx.caught;
                                else if (network->gameWon) sound = &sfx.win;
                                sfx.play(*sound);

                                if (network->gameWon && level > bestLevel) {
                                    bestLevel = level;
                                    SaveBestLevel(bestLevel);
                                }
                            }
                        }
                    }
                }

                // --- Right click: place a decoy ---
                if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
                    Node* clicked = nodeAt(mousePos);
                    if (clicked) {
                        if (decoyCharges <= 0) {
                            network->consoleLog = "No decoys left. Visit a Data Cache to get more.";
                            sfx.play(sfx.invalid);
                        } else if (clicked == network->playerNode) {
                            network->consoleLog = "Place the decoy on a different node, away from you.";
                            sfx.play(sfx.invalid);
                        } else {
                            decoyCharges--;
                            decoyNode = clicked;
                            decoyTimer = DECOY_DURATION;
                            for (auto& bot : bots) bot.isLured = false;
                            network->consoleLog = TextFormat("Decoy placed on %s. Bots will go after it for %d seconds.",
                                                             clicked->name.c_str(), (int)DECOY_DURATION);
                            sfx.play(sfx.decoy);
                        }
                    }
                }

                // --- E: fire an EMP that freezes nearby bots ---
                if (IsKeyPressed(KEY_E)) {
                    if (empCharges <= 0) {
                        network->consoleLog = "No EMPs left. Visit a Data Cache to get more.";
                        sfx.play(sfx.invalid);
                    } else {
                        std::vector<int> dist = network->hopDistances(network->playerNode);
                        int hit = 0;
                        for (auto& bot : bots) {
                            int d = dist[bot.currentNode->id];
                            if (d >= 0 && d <= EMP_RANGE) {
                                bot.freeze(EMP_DURATION);
                                hit++;
                            }
                        }
                        if (hit > 0) {
                            empCharges--;
                            empEffect = 0.6f;
                            network->consoleLog = TextFormat("EMP fired! %d bot%s frozen for %d seconds.",
                                                             hit, hit == 1 ? "" : "s", (int)EMP_DURATION);
                            sfx.play(sfx.emp);
                        } else {
                            network->consoleLog = TextFormat("No bots within %d steps of you. EMP not used.", EMP_RANGE);
                            sfx.play(sfx.invalid);
                        }
                    }
                }

                // --- Bots ---
                if (!network->gameOver && !network->gameWon) {
                    for (auto& bot : bots) {
                        bool justSpotted = false;
                        bool botMoved = bot.update(network->playerNode, decoyNode, network->nodes, deltaTime, justSpotted);
                        if (justSpotted) {
                            network->consoleLog = "A bot has spotted you! Get away, or press E to fire an EMP.";
                            sfx.play(sfx.spotted);
                        }
                        if (botMoved && bot.currentNode == network->playerNode && !network->gameOver) {
                            network->gameOver = true;
                            network->consoleLog = "A bot caught you.";
                            sfx.play(sfx.caught);
                        }
                    }
                }

                // --- Decoy lifetime: expires, or is destroyed when a bot reaches it ---
                if (decoyNode) {
                    decoyTimer -= deltaTime;
                    bool reached = false;
                    for (auto& bot : bots) if (bot.currentNode == decoyNode) reached = true;
                    if (reached || decoyTimer <= 0.0f) {
                        if (reached && !network->gameOver) network->consoleLog = "A bot reached your decoy and destroyed it.";
                        decoyNode = nullptr;
                        for (auto& bot : bots) bot.isLured = false;
                    }
                }

                if (empEffect > 0.0f) empEffect -= deltaTime;
            }

            // Smooth movement animations
            playerAnimT = std::min(1.0f, playerAnimT + deltaTime / PLAYER_ANIM_TIME);
            for (auto& bot : bots) bot.tickAnimation(deltaTime);
        }

        bool playing = !network->gameOver && !network->gameWon;
        bool interactive = screen == GameScreen::Playing && playing;
        bool detected = false;
        for (auto& bot : bots) if (bot.isChasing) detected = true;

        // Menu buttons are drawn and clicked during rendering; their actions run after the frame
        enum class MenuAction { None, Play, Resume, NewGame, HowTo, ToggleSound, Quit, Back } menuAction = MenuAction::None;

        // ===================== RENDER (onto the high-resolution canvas, in game coordinates) =====================
        BeginTextureMode(canvas);
        ClearBackground(COL_BG_BOTTOM);
        BeginMode2D(canvasCamera);

        // Background: soft gradient with a faint grid
        DrawRectangleGradientV(0, 0, SCREEN_W, SCREEN_H, COL_BG_TOP, COL_BG_BOTTOM);
        for (int x = 20; x < SCREEN_W; x += 40) DrawLineV({(float)x, 0}, {(float)x, (float)SCREEN_H}, COL_GRID);
        for (int y = 20; y < SCREEN_H; y += 40) DrawLineV({0, (float)y}, {(float)SCREEN_W, (float)y}, COL_GRID);

        float pulse = 0.55f + 0.45f * sinf((float)GetTime() * 5.0f);
        Vector2 playerPos = playerDrawPos();

        // Edges: faint in the background, bright for the moves available to you right now
        for (Node* node : network->nodes) {
            for (Edge* edge : node->neighbors) {
                if (node->id > edge->target->id) continue; // Each connection is stored twice; draw it once
                bool touchesPlayer = interactive && (node == network->playerNode || edge->target == network->playerNode);
                if (touchesPlayer) continue; // Drawn on top below
                Color lineColor = edge->locked ? Fade(COL_FIREWALL, 0.35f) : COL_EDGE;
                DrawLineEx(node->position, edge->target->position, 2.5f, lineColor);
            }
        }
        if (interactive) {
            for (Edge* edge : network->playerNode->neighbors) {
                Color lineColor = COL_ACCENT;
                if (edge->locked) lineColor = network->hasCredentialsCollected ? COL_KEY : COL_FIREWALL;
                DrawLineEx(network->playerNode->position, edge->target->position, 7.0f, Fade(lineColor, 0.18f));
                DrawLineEx(network->playerNode->position, edge->target->position, 3.5f, lineColor);
            }

            // Glowing rings on the nodes the player can move to
            for (Edge* edge : network->playerNode->neighbors) {
                Node* t = edge->target;
                Color ring = COL_ACCENT;
                if (edge->locked) ring = network->hasCredentialsCollected ? COL_KEY : COL_FIREWALL;
                bool hover = CheckCollisionPointCircle(mousePos, t->position, 28.0f);
                DrawGlow(t->position, 30.0f, ring, hover ? 1.0f : 0.6f);
                DrawRing(t->position, 32.0f, hover ? 39.0f : 35.0f, 0, 360, 48, Fade(ring, hover ? 1.0f : pulse));
            }
        }

        // EMP shockwave
        if (empEffect > 0.0f) {
            float t = 1.0f - empEffect / 0.6f;
            DrawRing(playerPos, 30 + t * 220, 38 + t * 220, 0, 360, 72, Fade(COL_BOT_FROZEN, 1.0f - t));
        }

        // Nodes
        for (Node* node : network->nodes) {
            Color fill = COL_NODE, border = COL_NODE_EDGE;
            if (node == network->playerNode) { fill = COL_VISITED; border = COL_PLAYER; }
            else if (node->hasFirewall) { fill = COL_FIREWALL_BG; border = COL_FIREWALL; }
            else if (node->name == "Exit Node") { fill = COL_EXIT_BG; border = COL_EXIT; }
            else if (node->hasCredentials) { fill = COL_NODE; border = COL_KEY; }
            else if (node->hasCache) { fill = COL_CACHE_BG; border = COL_CACHE; }
            else if (node->hacked) { fill = COL_VISITED; border = COL_VISITED_EDGE; }

            if (node->name == "Exit Node") DrawGlow(node->position, 28.0f, COL_EXIT, 0.8f);

            DrawCircleV(node->position, 28, fill);
            DrawRing(node->position, 26.0f, 29.0f, 0, 360, 48, border);

            float labelSize = 15;
            Vector2 labelDim = MeasureUI(node->name, labelSize);
            Rectangle labelBox = {node->position.x - labelDim.x / 2 - 6, node->position.y + 33, labelDim.x + 12, labelDim.y + 2};
            DrawRectangleRounded(labelBox, 0.5f, 6, Fade(COL_BG_BOTTOM, 0.85f));
            DrawUI(node->name, node->position.x - labelDim.x / 2, node->position.y + 34, labelSize, COL_TEXT);

            if (node->hasCredentials) {
                DrawUICentered("KEY", node->position.x, node->position.y - 11, 16, COL_KEY, true);
            } else if (node->hasCache) {
                DrawUICentered("+1", node->position.x, node->position.y - 11, 16, COL_CACHE, true);
            } else if (node->name == "Exit Node") {
                DrawUICentered("EXIT", node->position.x, node->position.y - 10, 14, COL_EXIT, true);
            }
        }

        // Decoy marker
        if (decoyNode && interactive) {
            DrawRing(decoyNode->position, 42.0f, 46.0f, 0, 360, 48, Fade(COL_DECOY, pulse));
            DrawTag(TextFormat("DECOY %.0fs", ceilf(decoyTimer)), decoyNode->position.x + 48, decoyNode->position.y + 4, COL_DECOY);
        }

        // Player token: glides between nodes
        DrawGlow(playerPos, 20.0f, COL_PLAYER, 1.0f);
        DrawCircleV(playerPos, 20, COL_PLAYER);
        DrawRing(playerPos, 19.0f, 21.5f, 0, 360, 36, WHITE);
        DrawUICentered("YOU", playerPos.x, playerPos.y - 8, 12, COL_BG_BOTTOM, true);

        // Bots: orange patrolling, red chasing, light blue frozen, pink lured. Bots sharing a node are offset.
        for (size_t i = 0; i < bots.size(); i++) {
            AntivirusBot& bot = bots[i];
            int stacked = 0;
            for (size_t j = 0; j < i; j++) if (bots[j].currentNode == bot.currentNode) stacked++;

            Vector2 pos = bot.drawPosition();
            pos.x += stacked * 14.0f;

            Color botColor = COL_BOT_PATROL;
            std::string label = "BOT";
            if (bot.isFrozen()) { botColor = COL_BOT_FROZEN; label = TextFormat("FROZEN %.1fs", bot.frozenTimer); }
            else if (bot.isLured) { botColor = COL_DECOY; label = "LURED"; }
            else if (bot.isChasing) { botColor = COL_BOT_CHASE; label = "CHASING"; }

            DrawGlow(pos, 15.0f, botColor, bot.isChasing ? 1.0f : 0.6f);
            DrawCircleV(pos, 15, botColor);
            DrawCircleV(pos, 6, COL_BG_BOTTOM); // "eye"
            DrawCircleV(pos, 3, botColor);
            DrawTag(label, pos.x + 48, pos.y - 22 - stacked * 20, botColor);
        }

        if (screen == GameScreen::Playing) {
            // --- HUD: top bar ---
            Rectangle topBar = {16, 10, SCREEN_W - 32.0f, 70};
            DrawRectangleRounded(topBar, 0.3f, 8, COL_PANEL);
            DrawRectangleRoundedLinesEx(topBar, 0.3f, 8, 1.5f, COL_PANEL_EDGE);

            DrawUI("HACKER ESCAPE", 34, 18, 26, COL_ACCENT, true);
            DrawUI("Click a glowing node to move  |  E: EMP  |  Right-click: decoy  |  R: new map  |  Esc: menu", 34, 52, 13, COL_MUTED);

            if (!bots.empty() && playing) {
                const AntivirusBot* next = nullptr;
                for (auto& bot : bots) if (!bot.isFrozen()) { next = &bot; break; }
                if (next) {
                    Color timerColor = next->isActive ? COL_BOT_CHASE : COL_BOT_PATROL;
                    const char* stateText = next->isActive ? "Bots move in" : "Bots start in";
                    DrawUICentered(TextFormat("%s %.1fs", stateText, next->timeUntilMove()), 810, 16, 22, timerColor, true);
                } else {
                    DrawUICentered("All bots frozen!", 810, 16, 22, COL_BOT_FROZEN, true);
                }
            }
            DrawUICentered(TextFormat("Level %d     Best: %d     Bots: %d", level, bestLevel, (int)bots.size()),
                           810, 50, 16, COL_TEXT);

            DrawUIRight(network->hasCredentialsCollected ? "Key: Collected" : "Key: Not found",
                        SCREEN_W - 34, 16, 20, network->hasCredentialsCollected ? COL_KEY : COL_MUTED, true);
            DrawUIRight(detected ? "A bot is chasing you!" : "Bots can't see you",
                        SCREEN_W - 34, 50, 16, detected ? COL_DANGER : COL_SUCCESS, detected);

            DrawLegend(776);

            // --- Message bar with tool charges ---
            Rectangle msgBar = {16, 804, SCREEN_W - 32.0f, 62};
            DrawRectangleRounded(msgBar, 0.3f, 8, COL_PANEL);
            DrawRectangleRoundedLinesEx(msgBar, 0.3f, 8, 1.5f, COL_PANEL_EDGE);
            DrawUI(network->consoleLog, 36, 824, 18, COL_TEXT);
            std::string decoyText = TextFormat("Decoys: %d", decoyCharges);
            std::string empText = TextFormat("EMPs: %d", empCharges);
            DrawUIRight(decoyText, SCREEN_W - 36, 824, 18, COL_DECOY, true);
            DrawUIRight(empText, SCREEN_W - 56 - MeasureUI(decoyText, 18, true).x, 824, 18, COL_BOT_FROZEN, true);
            if (sfx.muted) DrawUIRight("Sound off (M)", SCREEN_W - 36, 848, 12, COL_MUTED);

            // --- End-of-level card ---
            if (network->gameOver || network->gameWon) {
                DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(COL_BG_BOTTOM, 0.8f));
                Color accent = network->gameWon ? COL_EXIT : COL_BOT_CHASE;
                Rectangle card = {SCREEN_W / 2.0f - 330, 290, 660, 250};
                DrawRectangleRounded(card, 0.15f, 12, COL_PANEL);
                DrawRectangleRoundedLinesEx(card, 0.15f, 12, 3.0f, accent);
                if (network->gameOver) {
                    DrawUICentered(TextFormat("Caught on Level %d", level), SCREEN_W / 2, 330, 44, accent, true);
                    DrawUICentered("A bot reached you before you got out.", SCREEN_W / 2, 395, 20, COL_MUTED);
                    DrawUICentered("Press R to try again on a new map", SCREEN_W / 2, 440, 22, COL_TEXT, true);
                } else {
                    DrawUICentered(TextFormat("Level %d complete!", level), SCREEN_W / 2, 320, 44, accent, true);
                    DrawUICentered(TextFormat("Press Enter for Level %d", level + 1), SCREEN_W / 2, 395, 24, COL_TEXT, true);
                    DrawUICentered("Press R to replay this level", SCREEN_W / 2, 440, 20, COL_MUTED);
                }
                DrawUICentered("Esc: menu", SCREEN_W / 2, 495, 15, COL_MUTED);
            }
        } else {
            // Dim the map behind the menus
            DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(COL_BG_BOTTOM, 0.8f));

            if (screen == GameScreen::Menu) {
                // Title with a soft glow
                for (int i = 3; i >= 1; i--) {
                    DrawUICentered("HACKER ESCAPE", SCREEN_W / 2.0f, 150 - i, 84, Fade(COL_ACCENT, 0.08f), true);
                    DrawUICentered("HACKER ESCAPE", SCREEN_W / 2.0f, 150 + i, 84, Fade(COL_ACCENT, 0.08f), true);
                }
                DrawUICentered("HACKER ESCAPE", SCREEN_W / 2.0f, 150, 84, COL_ACCENT, true);
                DrawUICentered("Sneak through the network, grab the key and escape before the antivirus catches you.",
                               SCREEN_W / 2.0f, 255, 20, COL_MUTED);

                float bw = 340, bh = 58, bx = SCREEN_W / 2.0f - bw / 2, by = 320;
                if (runInProgress) {
                    if (DrawButton({bx, by, bw, bh}, TextFormat("Resume  (Level %d)", level), mousePos, true)) menuAction = MenuAction::Resume;
                    by += 72;
                    if (DrawButton({bx, by, bw, bh}, "New Game", mousePos, false)) menuAction = MenuAction::NewGame;
                } else {
                    if (DrawButton({bx, by, bw, bh}, "Play", mousePos, true)) menuAction = MenuAction::Play;
                }
                by += 72;
                if (DrawButton({bx, by, bw, bh}, "How to Play", mousePos, false)) menuAction = MenuAction::HowTo;
                by += 72;
                if (DrawButton({bx, by, bw, bh}, sfx.muted ? "Sound: Off" : "Sound: On", mousePos, false)) menuAction = MenuAction::ToggleSound;
                by += 72;
                if (DrawButton({bx, by, bw, bh}, "Quit", mousePos, false)) menuAction = MenuAction::Quit;

                DrawUICentered(bestLevel > 0 ? TextFormat("Best level cleared: %d", bestLevel) : "No levels cleared yet - good luck!",
                               SCREEN_W / 2.0f, by + 90, 18, COL_KEY);
                DrawUICentered(runInProgress ? "Enter: resume   |   M: mute   |   F11: fullscreen   |   Esc: quit"
                                             : "Enter: play   |   M: mute   |   F11: fullscreen   |   Esc: quit",
                               SCREEN_W / 2.0f, 820, 15, COL_MUTED);
            } else {
                // --- How to play ---
                Rectangle card = {130, 40, SCREEN_W - 260.0f, 800};
                DrawRectangleRounded(card, 0.06f, 12, COL_PANEL);
                DrawRectangleRoundedLinesEx(card, 0.06f, 12, 1.5f, COL_PANEL_EDGE);
                DrawUICentered("How to Play", SCREEN_W / 2.0f, 62, 40, COL_ACCENT, true);
                DrawUICentered("Get from the Gateway to the Exit without a bot landing on you.", SCREEN_W / 2.0f, 118, 20, COL_TEXT);

                struct Section { const char* title; Color color; std::vector<const char*> lines; };
                std::vector<Section> sections = {
                    {"1.  Moving", COL_ACCENT, {"Click a glowing (cyan) node to move there.",
                                                "Only the nodes joined to yours by a bright line glow - those are your moves."}},
                    {"2.  Key and Firewall", COL_KEY, {"The Firewall's connections are locked (rose).",
                                                       "Visit the Key Server first - then they turn gold and you can go through."}},
                    {"3.  Bots", COL_BOT_CHASE, {"Orange bots wander around. Get within 2-3 steps and they turn red and chase you.",
                                                 "Move far enough away and they lose track of you. If one lands on you, you're caught."}},
                    {"4.  Tools", COL_CACHE, {"E: EMP - freezes bots within 2 steps of you for 3 seconds.",
                                              "Right-click a node: Decoy - bots chase it instead of you for 5 seconds.",
                                              "Violet +1 nodes (Data Caches) give you an extra EMP or Decoy."}},
                    {"5.  Levels", COL_EXIT, {"Each level has a bigger network and more, faster bots.",
                                              "R: new map    |    M: mute    |    Esc: menu    |    F11: fullscreen"}},
                };
                float y = 170;
                for (auto& s : sections) {
                    DrawUI(s.title, 190, y, 22, s.color, true);
                    y += 32;
                    for (const char* line : s.lines) {
                        DrawUI(line, 222, y, 18, COL_TEXT);
                        y += 26;
                    }
                    y += 14;
                }
                DrawLegend(y + 6);
                if (DrawButton({SCREEN_W / 2.0f - 110, 760, 220, 52}, "Back", mousePos, true)) menuAction = MenuAction::Back;
            }
        }

        EndMode2D();
        EndTextureMode();

        // Draw the canvas scaled into the window (render textures are stored upside down)
        BeginDrawing();
        ClearBackground(BLACK);
        DrawTexturePro(canvas.texture,
                       {0, 0, (float)canvas.texture.width, -(float)canvas.texture.height},
                       {offsetX, offsetY, SCREEN_W * scale, SCREEN_H * scale},
                       {0, 0}, 0.0f, WHITE);
        EndDrawing();

        // Apply menu button clicks
        if (menuAction != MenuAction::None) sfx.play(sfx.click);
        switch (menuAction) {
            case MenuAction::Play:
            case MenuAction::NewGame: newGame(); break;
            case MenuAction::Resume: screen = GameScreen::Playing; break;
            case MenuAction::HowTo: screen = GameScreen::HowTo; break;
            case MenuAction::Back: screen = GameScreen::Menu; break;
            case MenuAction::ToggleSound: sfx.muted = !sfx.muted; break;
            case MenuAction::Quit: quitRequested = true; break;
            case MenuAction::None: break;
        }
    }

    sfx.unload();
    CloseAudioDevice();
    UnloadRenderTexture(canvas);
    UnloadFont(fontRegular);
    UnloadFont(fontBold);
    delete network;
    CloseWindow();
    return 0;
}
