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

// --- DIFFICULTY SCALING ---
// Each level makes the network bigger, adds bots, speeds them up and widens their vision.
struct LevelConfig {
    int mazeCols;       // Columns between the firewall and the exit
    int maxMazeSize;    // Max nodes per maze column
    int numBots;
    float botInterval;  // Seconds between bot steps
    int detectionRange; // Hops within which a bot spots the player
};

LevelConfig GetLevelConfig(int level) {
    LevelConfig c;
    c.mazeCols = std::min(2 + (level - 1) / 2, 5);
    c.maxMazeSize = std::min(5 + level / 3, 6);
    c.numBots = level <= 2 ? 1 : (level <= 5 ? 2 : 3);
    c.botInterval = std::max(0.6f, 1.5f - 0.1f * (level - 1));
    c.detectionRange = level < 4 ? 2 : 3;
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

    network->consoleLog = TextFormat(
        "LEVEL %d: Grab the key, breach the firewall, reach the exit. Stay out of bot range!", level);
}

void DrawTextCentered(const char* text, int centerX, int y, int fontSize, Color color) {
    DrawText(text, centerX - MeasureText(text, fontSize) / 2, y, fontSize, color);
}

void DrawTextRight(const char* text, int rightX, int y, int fontSize, Color color) {
    DrawText(text, rightX - MeasureText(text, fontSize), y, fontSize, color);
}

int main() {
    // Seed the random number generator so it's different every single launch
    srand(time(NULL));

    // HIGHDPI keeps window sizes in logical points on Retina screens (needed for SetWindowSize on macOS)
    SetConfigFlags(FLAG_WINDOW_RESIZABLE | FLAG_WINDOW_HIGHDPI | FLAG_MSAA_4X_HINT);
    InitWindow(SCREEN_W, SCREEN_H, "Hacker Escape");
    SetTargetFPS(60);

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

    NetworkGraph* network = nullptr;
    std::vector<AntivirusBot> bots;
    InitGame(network, bots, level);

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
        if (IsKeyPressed(KEY_R)) InitGame(network, bots, level); // New random map, same level
        if (network->gameWon && (IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE))) {
            level++;
            InitGame(network, bots, level);
        }

        if (!network->gameOver && !network->gameWon) {

            // Player Logic
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                for (Node* node : network->nodes) {
                    if (CheckCollisionPointCircle(mousePos, node->position, 25.0f)) {
                        if (network->movePlayer(node)) {
                            for (auto& bot : bots) {
                                if (network->playerNode == bot.currentNode) {
                                    // Walking into the bot is a loss, even on the Exit Node
                                    network->gameOver = true;
                                    network->gameWon = false;
                                    network->consoleLog = "CRITICAL ERROR: Walked into Antivirus!";
                                }
                            }
                            if (network->gameWon && level > bestLevel) {
                                bestLevel = level;
                                SaveBestLevel(bestLevel);
                            }
                        }
                        break; // One click selects at most one node
                    }
                }
            }

            // Real-Time Bot Logic
            if (!network->gameOver && !network->gameWon) {
                for (auto& bot : bots) {
                    bool justSpotted = false;
                    bool botMoved = bot.update(network->playerNode, network->nodes, deltaTime, justSpotted);
                    if (justSpotted) {
                        network->consoleLog = "ALERT: Antivirus has detected you! Get out of its range!";
                    }
                    if (botMoved && bot.currentNode == network->playerNode) {
                        network->gameOver = true;
                        network->consoleLog = "CRITICAL ERROR: Caught by Antivirus!";
                    }
                }
            }
        }

        bool playing = !network->gameOver && !network->gameWon;
        bool detected = false;
        for (auto& bot : bots) if (bot.isChasing) detected = true;

        // --- RENDER GRAPHICS (onto the fixed-size canvas) ---
        BeginTextureMode(canvas);
        ClearBackground(GetColor(0x111111FF));

        // HUD: left
        DrawText("HACKER ESCAPE", 30, 20, 24, GREEN);
        DrawText("Click a glowing node to move  |  R: new map  |  F11: fullscreen", 30, 52, 14, GRAY);

        // HUD: centre
        if (!bots.empty() && playing) {
            Color timerColor = bots[0].isActive ? RED : ORANGE;
            const char* stateText = bots[0].isActive ? "BOTS MOVE IN:" : "BOTS WAKE IN:";
            DrawTextCentered(TextFormat("%s %.1f s", stateText, bots[0].timeUntilMove()), 760, 20, 22, timerColor);
        }
        DrawTextCentered(TextFormat("LEVEL %d     BEST: %d     BOTS: %d", level, bestLevel, (int)bots.size()),
                         760, 50, 18, SKYBLUE);

        // HUD: right
        std::string invText = "Credentials: " + std::string(network->hasCredentialsCollected ? "[UNLOCKED]" : "[MISSING]");
        DrawTextRight(invText.c_str(), 1290, 20, 20, network->hasCredentialsCollected ? GREEN : RED);
        DrawTextRight(detected ? "STATUS: DETECTED" : "STATUS: HIDDEN", 1290, 50, 18, detected ? RED : GREEN);

        // Console
        DrawRectangle(30, 810, 1260, 50, BLACK);
        DrawRectangleLines(30, 810, 1260, 50, DARKGREEN);
        DrawText(network->consoleLog.c_str(), 45, 825, 18, GREEN);

        // Edges (the ones touching the player are brighter)
        for (Node* node : network->nodes) {
            for (Edge* edge : node->neighbors) {
                bool touchesPlayer = node == network->playerNode || edge->target == network->playerNode;
                Color lineColor = edge->locked ? RED : (touchesPlayer && playing ? GREEN : DARKGREEN);
                DrawLineEx(node->position, edge->target->position, touchesPlayer ? 5.0f : 4.0f, lineColor);
            }
        }

        // Glowing rings on the nodes the player can move to
        if (playing) {
            float pulse = 0.55f + 0.45f * sinf((float)GetTime() * 5.0f);
            for (Edge* edge : network->playerNode->neighbors) {
                Node* t = edge->target;
                Color ring = SKYBLUE;
                if (edge->locked) ring = network->hasCredentialsCollected ? GOLD : RED;
                bool hover = CheckCollisionPointCircle(mousePos, t->position, 25.0f);
                DrawRing(t->position, 31.0f, hover ? 40.0f : 36.0f, 0, 360, 48, Fade(ring, hover ? 1.0f : pulse));
            }
        }

        // Nodes
        for (Node* node : network->nodes) {
            Color nodeColor = DARKGRAY;
            if (node == network->playerNode) nodeColor = GOLD;
            else if (node->hacked) nodeColor = BLUE;
            else if (node->hasFirewall) nodeColor = MAROON;
            else if (node->name == "Exit Node") nodeColor = DARKGREEN;

            DrawCircleV(node->position, 28, nodeColor);
            DrawCircleLines(node->position.x, node->position.y, 28.0f, GREEN);

            int fontSize = 14;
            int textWidth = MeasureText(node->name.c_str(), fontSize);
            DrawRectangle(node->position.x - textWidth / 2 - 4, node->position.y + 32, textWidth + 8, fontSize + 4, GetColor(0x111111FF));
            DrawText(node->name.c_str(), node->position.x - textWidth / 2, node->position.y + 34, fontSize, WHITE);

            if (node->hasCredentials) {
                DrawText("KEY", node->position.x - 14, node->position.y - 8, 14, YELLOW);
            }
        }

        // Bots: orange while patrolling, red while chasing. Bots sharing a node are offset.
        for (size_t i = 0; i < bots.size(); i++) {
            AntivirusBot& bot = bots[i];
            int stacked = 0;
            for (size_t j = 0; j < i; j++) if (bots[j].currentNode == bot.currentNode) stacked++;

            Vector2 pos = bot.currentNode->position;
            pos.x += stacked * 14.0f;

            Color botColor = bot.isChasing ? RED : ORANGE;
            const char* label = bot.isChasing ? "BOT !" : "BOT";
            DrawCircleV(pos, 16, botColor);
            int textWidth = MeasureText(label, 12);
            int labelY = pos.y - 36 - stacked * 14;
            DrawRectangle(pos.x - textWidth / 2 - 2, labelY - 1, textWidth + 4, 14, GetColor(0x111111FF));
            DrawText(label, pos.x - textWidth / 2, labelY, 12, botColor);
        }

        // End-of-level overlays
        if (network->gameOver) {
            DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.85f));
            DrawTextCentered(TextFormat("SYSTEM BREACHED! CAUGHT ON LEVEL %d.", level), SCREEN_W / 2, 390, 32, RED);
            DrawTextCentered("PRESS 'R' TO RETRY WITH A NEW MAP", SCREEN_W / 2, 450, 20, GRAY);
        } else if (network->gameWon) {
            DrawRectangle(0, 0, SCREEN_W, SCREEN_H, Fade(BLACK, 0.85f));
            DrawTextCentered(TextFormat("LEVEL %d CLEARED! NETWORK ESCAPED.", level), SCREEN_W / 2, 370, 32, GREEN);
            DrawTextCentered(TextFormat("PRESS ENTER FOR LEVEL %d", level + 1), SCREEN_W / 2, 430, 22, WHITE);
            DrawTextCentered("PRESS 'R' TO REPLAY THIS LEVEL", SCREEN_W / 2, 470, 18, GRAY);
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
    delete network;
    CloseWindow();
    return 0;
}
