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

const int SCREEN_W = 1320;
const int SCREEN_H = 880;
const char* SAVE_FILE = "hacker_escape_save.txt";

// --- TOOLS ---
const float EMP_DURATION = 3.0f;   // Seconds bots stay frozen
const int EMP_RANGE = 2;           // Hops from the player
const float DECOY_DURATION = 5.0f; // Seconds a decoy lasts
const int MAX_CHARGES = 3;         // Max charges per tool
const float REHACK_TIME = 0.15f;   // Moving back into a node you already hacked is quick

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
            Font f = LoadFontEx(p.c_str(), 64, nullptr, 0);
            SetTextureFilter(f.texture, TEXTURE_FILTER_BILINEAR);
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
            Node* node = network->nodes.back();

            // How long it takes to break in: ordinary nodes 0.4-0.9s, special nodes longer
            node->hackTime = 0.4f + (rand() % 6) * 0.1f;
            if (isFirewall) node->hackTime = 1.5f;
            if (col == numCols - 1) node->hackTime = 1.0f;

            layers[col].push_back(node);
            nextId++;
        }
    }

    // --- STEP 3: INJECT THE KEY ---
    int keyNodeIndex = rand() % colSizes[1];
    layers[1][keyNodeIndex]->hasCredentials = true;
    layers[1][keyNodeIndex]->name = "Key Server";
    layers[1][keyNodeIndex]->hackTime = 0.8f;

    // --- STEP 4: FORWARD STITCHING (Guarantee a path) ---
    for (int col = 0; col < numCols - 1; col++) {
        bool lockEdge = (col == 1); // Edges hitting the Firewall (Col 2) are locked

        for (Node* n1 : layers[col]) {
            Node* n2 = layers[col + 1][rand() % layers[col + 1].size()];
            network->addEdge(n1->id, n2->id, lockEdge);

            // Extra forward routes inside the maze give the player choices
            if (col >= firstMaze && col < lastMaze && rand() % 100 < 30) {
                Node* n3 = layers[col + 1][rand() % layers[col + 1].size()];
                network->addEdge(n1->id, n3->id);
            }
        }

        // Anti-Orphan Check: Ensure every node in the next column has at least one incoming wire
        for (Node* n2 : layers[col + 1]) {
            bool hasIncoming = false;
            for (Edge* e : n2->neighbors) {
                for (Node* prev : layers[col]) if (e->target == prev) hasIncoming = true;
            }
            if (!hasIncoming) {
                Node* n1 = layers[col][rand() % layers[col].size()];
                network->addEdge(n1->id, n2->id, lockEdge);
            }
        }
    }

    // --- STEP 5: CROSS-LINKING (Create Loops/Jukes) ---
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

int main() {
    // Seed the random number generator so it's different every single launch
    srand(time(NULL));

    // HIGHDPI keeps window sizes in logical points on Retina screens (needed for SetWindowSize on macOS)
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIGHDPI | FLAG_MSAA_4X_HINT);
    InitWindow(SCREEN_W, SCREEN_H, "Hacker Escape");
    SetTargetFPS(60);

    fontRegular = LoadGameFont("Poppins-Regular.ttf");
    fontBold = LoadGameFont("Poppins-SemiBold.ttf");

    // The game is drawn onto a fixed 1320x880 canvas and scaled to fit the window,
    // so it works on any screen size, resized windows and fullscreen.
    RenderTexture2D canvas = LoadRenderTexture(SCREEN_W, SCREEN_H);
    SetTextureFilter(canvas.texture, TEXTURE_FILTER_BILINEAR);

    // Shrink the starting window if the monitor is smaller than the game
    int monitor = GetCurrentMonitor();
    float fit = std::min(1.0f, std::min(GetMonitorWidth(monitor) * 0.95f / SCREEN_W,
                                        GetMonitorHeight(monitor) * 0.88f / SCREEN_H));
    if (fit < 1.0f) {
        int w = (int)(SCREEN_W * fit), h = (int)(SCREEN_H * fit);
        SetWindowSize(w, h);
        SetWindowPosition((GetMonitorWidth(monitor) - w) / 2, (GetMonitorHeight(monitor) - h) / 2);
    }

    int level = 1;
    int bestLevel = LoadBestLevel();

    // Tool charges carry over between levels; retrying a level restores what you started it with
    int empCharges = 1, decoyCharges = 1;
    int levelStartEmp = 1, levelStartDecoy = 1;

    NetworkGraph* network = nullptr;
    std::vector<AntivirusBot> bots;

    Node* hackTarget = nullptr;  // Node the player is currently breaking into
    float hackProgress = 0.0f;   // 0..1
    Node* decoyNode = nullptr;
    float decoyTimer = 0.0f;
    float empEffect = 0.0f;      // Visual pulse after firing an EMP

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
        hackTarget = nullptr;
        hackProgress = 0.0f;
        decoyNode = nullptr;
        decoyTimer = 0.0f;
        empEffect = 0.0f;
    };

    InitGame(network, bots, level);

    auto nodeAt = [&](Vector2 p) -> Node* {
        for (Node* node : network->nodes) {
            if (CheckCollisionPointCircle(p, node->position, 28.0f)) return node;
        }
        return nullptr;
    };

    while (!WindowShouldClose()) {
        float deltaTime = GetFrameTime();

        // Letterbox the canvas into the window and map the mouse back to canvas coordinates
        float scale = std::min(GetScreenWidth() / (float)SCREEN_W, GetScreenHeight() / (float)SCREEN_H);
        float offsetX = (GetScreenWidth() - SCREEN_W * scale) / 2.0f;
        float offsetY = (GetScreenHeight() - SCREEN_H * scale) / 2.0f;
        SetMouseOffset((int)-offsetX, (int)-offsetY);
        SetMouseScale(1.0f / scale, 1.0f / scale);
        Vector2 mousePos = GetMousePosition();

        if (IsKeyPressed(KEY_F11)) ToggleFullscreen();
        if (IsKeyPressed(KEY_R)) startLevel(false); // New random map, same level
        if (network->gameWon && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE))) startLevel(true);

        if (!network->gameOver && !network->gameWon) {

            // --- Left click: start hacking into a connected node ---
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                Node* clicked = nodeAt(mousePos);
                if (clicked == network->playerNode) {
                    if (hackTarget) {
                        hackTarget = nullptr;
                        network->consoleLog = "Hack cancelled.";
                    }
                } else if (clicked && clicked != hackTarget) {
                    MoveCheck check = network->checkMove(clicked);
                    if (check == MoveCheck::NotConnected) {
                        network->consoleLog = "You can only move to nodes connected to yours (the glowing ones).";
                    } else if (check == MoveCheck::LockedNoKey) {
                        network->consoleLog = "This connection is locked. Find the Key Server first.";
                    } else {
                        hackTarget = clicked;
                        hackProgress = 0.0f;
                        network->consoleLog = "Hacking into " + clicked->name + "...";
                    }
                }
            }

            // --- Right click: place a decoy ---
            if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT)) {
                Node* clicked = nodeAt(mousePos);
                if (clicked) {
                    if (decoyCharges <= 0) {
                        network->consoleLog = "No decoys left. Hack a Data Cache to get more.";
                    } else if (clicked == network->playerNode) {
                        network->consoleLog = "Place the decoy on a different node, away from you.";
                    } else {
                        decoyCharges--;
                        decoyNode = clicked;
                        decoyTimer = DECOY_DURATION;
                        for (auto& bot : bots) bot.isLured = false;
                        network->consoleLog = TextFormat("Decoy placed on %s. Bots will go after it for %d seconds.",
                                                         clicked->name.c_str(), (int)DECOY_DURATION);
                    }
                }
            }

            // --- E: fire an EMP that freezes nearby bots ---
            if (IsKeyPressed(KEY_E)) {
                if (empCharges <= 0) {
                    network->consoleLog = "No EMPs left. Hack a Data Cache to get more.";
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
                    } else {
                        network->consoleLog = TextFormat("No bots within %d steps of you. EMP not used.", EMP_RANGE);
                    }
                }
            }

            // --- Hacking progress ---
            if (hackTarget) {
                float needed = hackTarget->hacked ? REHACK_TIME : hackTarget->hackTime;
                hackProgress += deltaTime / needed;
                if (hackProgress >= 1.0f) {
                    Node* target = hackTarget;
                    hackTarget = nullptr;
                    hackProgress = 0.0f;

                    if (network->movePlayer(target)) {
                        if (target->hasCache) {
                            target->hasCache = false;
                            bool giveEmp = (rand() % 2 == 0);
                            if (empCharges >= MAX_CHARGES) giveEmp = false;
                            if (decoyCharges >= MAX_CHARGES) giveEmp = true;
                            if (empCharges >= MAX_CHARGES && decoyCharges >= MAX_CHARGES) {
                                network->consoleLog = "Data Cache found, but your tools are already full.";
                            } else if (giveEmp) {
                                empCharges++;
                                network->consoleLog = "Data Cache found: +1 EMP!";
                            } else {
                                decoyCharges++;
                                network->consoleLog = "Data Cache found: +1 Decoy!";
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
                        if (network->gameWon && level > bestLevel) {
                            bestLevel = level;
                            SaveBestLevel(bestLevel);
                        }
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
                    }
                    if (botMoved && bot.currentNode == network->playerNode) {
                        network->gameOver = true;
                        network->consoleLog = "A bot caught you.";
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

        bool playing = !network->gameOver && !network->gameWon;
        bool detected = false;
        for (auto& bot : bots) if (bot.isChasing) detected = true;

        // --- RENDER GRAPHICS (onto the fixed-size canvas) ---
        BeginTextureMode(canvas);
        ClearBackground(GetColor(0x111111FF));

        // HUD: left
        DrawUI("HACKER ESCAPE", 30, 14, 28, GREEN, true);
        DrawUI("Click a glowing node to move   |   E: EMP   |   Right-click: decoy   |   R: new map", 30, 52, 15, LIGHTGRAY);

        // HUD: centre
        if (!bots.empty() && playing) {
            const AntivirusBot* next = nullptr;
            for (auto& bot : bots) if (!bot.isFrozen()) { next = &bot; break; }
            if (next) {
                Color timerColor = next->isActive ? RED : ORANGE;
                const char* stateText = next->isActive ? "Bots move in" : "Bots start in";
                DrawUICentered(TextFormat("%s %.1fs", stateText, next->timeUntilMove()), 760, 12, 24, timerColor, true);
            } else {
                DrawUICentered("All bots frozen!", 760, 12, 24, SKYBLUE, true);
            }
        }
        DrawUICentered(TextFormat("Level %d     Best: %d     Bots: %d", level, bestLevel, (int)bots.size()),
                       760, 48, 18, SKYBLUE);

        // HUD: right
        DrawUIRight(network->hasCredentialsCollected ? "Key: Collected" : "Key: Not found",
                    1290, 14, 22, network->hasCredentialsCollected ? GREEN : RED, true);
        DrawUIRight(detected ? "A bot is chasing you!" : "Bots can't see you",
                    1290, 48, 18, detected ? RED : GREEN);

        // Console with tool charges
        DrawRectangle(30, 810, 1260, 50, BLACK);
        DrawRectangleLines(30, 810, 1260, 50, DARKGREEN);
        DrawUI(network->consoleLog, 45, 823, 18, GREEN);
        DrawUIRight(TextFormat("Decoys: %d", decoyCharges), 1275, 823, 18, PINK, true);
        DrawUIRight(TextFormat("EMPs: %d", empCharges), 1155, 823, 18, SKYBLUE, true);

        // Edges (the ones touching the player are brighter)
        for (Node* node : network->nodes) {
            for (Edge* edge : node->neighbors) {
                bool touchesPlayer = node == network->playerNode || edge->target == network->playerNode;
                Color lineColor = edge->locked ? RED : (touchesPlayer && playing ? GREEN : DARKGREEN);
                DrawLineEx(node->position, edge->target->position, touchesPlayer ? 5.0f : 4.0f, lineColor);
            }
        }

        float pulse = 0.55f + 0.45f * sinf((float)GetTime() * 5.0f);

        // Glowing rings on the nodes the player can move to
        if (playing) {
            for (Edge* edge : network->playerNode->neighbors) {
                Node* t = edge->target;
                Color ring = SKYBLUE;
                if (edge->locked) ring = network->hasCredentialsCollected ? GOLD : RED;
                bool hover = CheckCollisionPointCircle(mousePos, t->position, 28.0f);
                DrawRing(t->position, 31.0f, hover ? 40.0f : 36.0f, 0, 360, 48, Fade(ring, hover ? 1.0f : pulse));
            }
        }

        // EMP shockwave
        if (empEffect > 0.0f) {
            float t = 1.0f - empEffect / 0.6f;
            DrawRing(network->playerNode->position, 30 + t * 220, 36 + t * 220, 0, 360, 72, Fade(SKYBLUE, 1.0f - t));
        }

        // Nodes
        for (Node* node : network->nodes) {
            Color nodeColor = DARKGRAY;
            if (node == network->playerNode) nodeColor = GOLD;
            else if (node->hacked) nodeColor = BLUE;
            else if (node->hasFirewall) nodeColor = MAROON;
            else if (node->name == "Exit Node") nodeColor = DARKGREEN;
            else if (node->hasCache) nodeColor = GetColor(0x1E6F80FF);

            DrawCircleV(node->position, 28, nodeColor);
            DrawCircleLines(node->position.x, node->position.y, 28.0f, node->hasCache ? SKYBLUE : GREEN);

            float labelSize = 15;
            Vector2 labelDim = MeasureUI(node->name, labelSize);
            DrawRectangle(node->position.x - labelDim.x / 2 - 4, node->position.y + 31, labelDim.x + 8, labelDim.y + 2, GetColor(0x111111FF));
            DrawUI(node->name, node->position.x - labelDim.x / 2, node->position.y + 32, labelSize, WHITE);

            // Inside the circle: KEY marker and the hack time for nodes you could move to
            bool reachable = playing && network->checkMove(node) == MoveCheck::Ok;
            std::string timeText = TextFormat("%.1fs", node->hacked ? REHACK_TIME : node->hackTime);
            if (node->hasCredentials) {
                DrawUICentered("KEY", node->position.x, node->position.y - (reachable ? 20 : 11), 16, YELLOW, true);
                if (reachable) DrawUICentered(timeText, node->position.x, node->position.y, 14, WHITE);
            } else if (node->hasCache && !reachable) {
                DrawUICentered("+1", node->position.x, node->position.y - 11, 16, SKYBLUE, true);
            } else if (reachable) {
                DrawUICentered(timeText, node->position.x, node->position.y - 10, 15, WHITE, true);
            }
        }

        // Hacking progress ring
        if (hackTarget && playing) {
            DrawRing(hackTarget->position, 30.0f, 38.0f, -90.0f, -90.0f + 360.0f * hackProgress, 64, LIME);
        }

        // Decoy marker
        if (decoyNode && playing) {
            DrawRing(decoyNode->position, 42.0f, 46.0f, 0, 360, 48, Fade(PINK, pulse));
            // Tag sits to the right of the node so it never covers the name of the node above
            std::string tag = TextFormat("DECOY %.0fs", ceilf(decoyTimer));
            Vector2 dim = MeasureUI(tag, 13, true);
            float tx = decoyNode->position.x + 50, ty = decoyNode->position.y + 2;
            DrawRectangle(tx - 3, ty - 1, dim.x + 6, dim.y + 2, GetColor(0x111111FF));
            DrawUI(tag, tx, ty, 13, PINK, true);
        }

        // Bots: orange patrolling, red chasing, blue frozen, pink lured. Bots sharing a node are offset.
        for (size_t i = 0; i < bots.size(); i++) {
            AntivirusBot& bot = bots[i];
            int stacked = 0;
            for (size_t j = 0; j < i; j++) if (bots[j].currentNode == bot.currentNode) stacked++;

            Vector2 pos = bot.currentNode->position;
            pos.x += stacked * 14.0f;

            Color botColor = ORANGE;
            std::string label = "BOT";
            if (bot.isFrozen()) { botColor = SKYBLUE; label = TextFormat("FROZEN %.1fs", bot.frozenTimer); }
            else if (bot.isLured) { botColor = PINK; label = "LURED"; }
            else if (bot.isChasing) { botColor = RED; label = "CHASING"; }

            DrawCircleV(pos, 16, botColor);
            // Tag sits to the right of the node so it never covers the name of the node above
            Vector2 dim = MeasureUI(label, 13, true);
            float labelX = bot.currentNode->position.x + 50;
            float labelY = bot.currentNode->position.y - 20 - stacked * 18;
            DrawRectangle(labelX - 3, labelY - 1, dim.x + 6, dim.y + 2, GetColor(0x111111FF));
            DrawUI(label, labelX, labelY, 13, botColor, true);
        }

        // End-of-level overlays
        if (network->gameOver) {
            DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.85f));
            DrawUICentered(TextFormat("Caught on Level %d", level), SCREEN_W / 2, 370, 44, RED, true);
            DrawUICentered("Press R to try again on a new map", SCREEN_W / 2, 440, 22, LIGHTGRAY);
        } else if (network->gameWon) {
            DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.85f));
            DrawUICentered(TextFormat("Level %d complete - you escaped!", level), SCREEN_W / 2, 350, 44, GREEN, true);
            DrawUICentered(TextFormat("Press Enter for Level %d", level + 1), SCREEN_W / 2, 420, 24, WHITE, true);
            DrawUICentered("Press R to replay this level", SCREEN_W / 2, 460, 20, LIGHTGRAY);
        }

        EndTextureMode();

        // Draw the canvas scaled into the window (render textures are stored upside down)
        BeginDrawing();
        ClearBackground(BLACK);
        DrawTexturePro(canvas.texture,
                       {0, 0, (float)SCREEN_W, -(float)SCREEN_H},
                       {offsetX, offsetY, SCREEN_W * scale, SCREEN_H * scale},
                       {0, 0}, 0.0f, WHITE);
        EndDrawing();
    }

    UnloadRenderTexture(canvas);
    UnloadFont(fontRegular);
    UnloadFont(fontBold);
    delete network;
    CloseWindow();
    return 0;
}
