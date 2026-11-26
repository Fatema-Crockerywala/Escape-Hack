#include <raylib.h>
#include <vector>
#include <string>
#include <cstdlib> // For rand()
#include <ctime>   // For time()
#include "Node.h"
#include "Graph.h"
#include "Bot.h"

// Procedural Map Generator
void InitGame(NetworkGraph*& network, std::vector<AntivirusBot>& bots) {
    if (network) delete network; 
    network = new NetworkGraph();
    bots.clear();

    int screenWidth = 1320;
    int screenHeight = 880;

    // --- STEP 1: DEFINE THE COLUMNS (LAYERS) ---
    // We divide the network into 6 columns across the screen.
    // The numbers represent how many nodes spawn in each column.
    int numCols = 6;
    std::vector<int> colSizes = {1, 4, 1, 6, 6, 1}; 
    std::vector<std::vector<Node*>> layers(numCols);
    
    int nextId = 0;
    
    // Cyberpunk name pools for random generation
    const char* prefix[] = {"Proxy", "Router", "Relay", "Switch", "Data", "Node"};
    const char* suffix[] = {"Alpha", "Beta", "Core", "Null", "Void", "Sec"};

    // --- STEP 2: SPAWN NODES WITH RANDOM JITTER ---
    for (int col = 0; col < numCols; col++) {
        int nodesInCol = colSizes[col];
        // Calculate X position for this column
        int colX = 100 + col * ((screenWidth - 250) / (numCols - 1));

        for (int i = 0; i < nodesInCol; i++) {
            // Calculate Y position with random visual jitter
            int spacingY = screenHeight / (nodesInCol + 1);
            int posY = spacingY * (i + 1) + (rand() % 80 - 40); 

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
    // Pick one random node in Column 1 (before the firewall) to hold the Key
    int keyNodeIndex = rand() % colSizes[1];
    layers[1][keyNodeIndex]->hasCredentials = true;
    layers[1][keyNodeIndex]->name = "Key Server";

    // --- STEP 4: FORWARD STITCHING (Guarantee a path) ---
    for (int col = 0; col < numCols - 1; col++) {
        // Every node must point forward to at least one random node in the next column
        for (Node* n1 : layers[col]) {
            Node* n2 = layers[col+1][rand() % layers[col+1].size()];
            bool lockEdge = (col == 1); // Edges hitting the Firewall (Col 2) are locked
            network->addEdge(n1->id, n2->id, lockEdge);
        }
        
        // Anti-Orphan Check: Ensure every node in the next column has at least one incoming wire
        for (Node* n2 : layers[col+1]) {
            if (n2->neighbors.empty()) {
                Node* n1 = layers[col][rand() % layers[col].size()];
                bool lockEdge = (col == 1);
                network->addEdge(n1->id, n2->id, lockEdge);
            }
        }
    }

    // --- STEP 5: CROSS-LINKING (Create Loops/Jukes) ---
    // Only in the maze zones (Columns 3 and 4)
    for (int col = 3; col < 5; col++) {
        for (size_t i = 0; i < layers[col].size() - 1; i++) {
            // 40% chance to connect to the node directly below it
            if (rand() % 100 < 40) {
                network->addEdge(layers[col][i]->id, layers[col][i+1]->id);
            }
        }
    }

    // --- STEP 6: SPAWN BOT ---
    bots.push_back(AntivirusBot(layers[numCols - 1][0])); // Always spawns at Exit
}

int main() {
    const int screenWidth = 1320;
    const int screenHeight = 880;
    
    // Seed the random number generator so it's different every single launch
    srand(time(NULL));

    SetConfigFlags(FLAG_WINDOW_RESIZABLE); 
    InitWindow(screenWidth, screenHeight, "Hacker Escape - Infinite Roguelike");
    SetTargetFPS(60);

    NetworkGraph* network = nullptr;
    std::vector<AntivirusBot> bots;
    InitGame(network, bots);

    while (!WindowShouldClose()) {
        float deltaTime = GetFrameTime(); 
        
        if (IsKeyPressed(KEY_F11)) ToggleFullscreen();
        if (IsKeyPressed(KEY_R)) InitGame(network, bots); // Generates a brand new random map!

        if (!network->gameOver && !network->gameWon) {
            
            // Player Logic
            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                Vector2 mousePos = GetMousePosition();
                for (Node* node : network->nodes) {
                    if (CheckCollisionPointCircle(mousePos, node->position, 25.0f)) {
                        bool playerMoved = network->movePlayer(node);
                        if (playerMoved) {
                            for (auto& bot : bots) {
                                if (network->playerNode == bot.currentNode) {
                                    // Walking into the bot is a loss, even on the Exit Node
                                    network->gameOver = true;
                                    network->gameWon = false;
                                    network->consoleLog = "CRITICAL ERROR: Walked into Antivirus!";
                                }
                            }
                        }
                        break; // One click selects at most one node
                    }
                }
            }

            // Real-Time Bot Logic
            if (!network->gameOver && !network->gameWon) {
                for (auto& bot : bots) {
                    bool botMoved = bot.update(network->playerNode, network->nodes, deltaTime);
                    if (botMoved && bot.currentNode == network->playerNode) {
                        network->gameOver = true;
                        network->consoleLog = "CRITICAL ERROR: Caught by Antivirus!";
                    }
                }
            }
        }

        // --- RENDER GRAPHICS ---
        BeginDrawing();
        ClearBackground(GetColor(0x111111FF)); 

        DrawText("HACKER ESCAPE: INFINITE SYSTEM", 30, 20, 24, GREEN);
        DrawText("Press 'R' to Generate a New Random Network", 30, 50, 16, GRAY);
        
        std::string invText = "Credentials: " + std::string(network->hasCredentialsCollected ? "[UNLOCKED]" : "[MISSING]");
        DrawText(invText.c_str(), 1080, 25, 20, network->hasCredentialsCollected ? GREEN : RED);

        if (!bots.empty() && !network->gameOver && !network->gameWon) {
            float timeLeft = bots[0].isActive ? (bots[0].moveInterval - bots[0].timer) : (bots[0].initialDelay - bots[0].timer);
            if (timeLeft < 0) timeLeft = 0.0f;
            
            Color timerColor = bots[0].isActive ? RED : ORANGE;
            const char* stateText = bots[0].isActive ? "BOT MOVES IN:" : "BOT WAKES IN:";
            DrawText(TextFormat("%s %.1f s", stateText, timeLeft), 550, 25, 24, timerColor);
        }

        DrawRectangle(30, 810, 1260, 50, BLACK);
        DrawRectangleLines(30, 810, 1260, 50, DARKGREEN);
        DrawText(network->consoleLog.c_str(), 45, 825, 18, GREEN);

        for (Node* node : network->nodes) {
            for (Edge* edge : node->neighbors) {
                Color lineColor = edge->locked ? RED : DARKGREEN;
                DrawLineEx(node->position, edge->target->position, 4.0f, lineColor); 
            }
        }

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
            DrawRectangle(node->position.x - textWidth/2 - 4, node->position.y + 32, textWidth + 8, fontSize + 4, GetColor(0x111111FF));
            DrawText(node->name.c_str(), node->position.x - textWidth/2, node->position.y + 34, fontSize, WHITE);

            if (node->hasCredentials) {
                DrawText("KEY", node->position.x - 14, node->position.y - 8, 14, YELLOW);
            }
        }

        for (auto& bot : bots) {
            DrawCircleV(bot.currentNode->position, 16, RED);
            int textWidth = MeasureText("BOT", 12);
            DrawRectangle(bot.currentNode->position.x - textWidth/2 - 2, bot.currentNode->position.y - 36, textWidth + 4, 14, GetColor(0x111111FF));
            DrawText("BOT", bot.currentNode->position.x - textWidth/2, bot.currentNode->position.y - 35, 12, RED);
        }

        if (network->gameOver) {
            DrawRectangle(0, 0, screenWidth, screenHeight, Fade(BLACK, 0.85f));
            DrawText("SYSTEM BREACHED! CAUGHT BY ANTIVIRUS.", 350, 400, 30, RED);
            DrawText("PRESS 'R' TO GENERATE NEW MAP", 480, 460, 20, GRAY);
        } else if (network->gameWon) {
            DrawRectangle(0, 0, screenWidth, screenHeight, Fade(BLACK, 0.85f));
            DrawText("SUCCESS! NETWORK EVADED & ESCAPED.", 380, 400, 30, GREEN);
            DrawText("PRESS 'R' TO HACK NEXT NETWORK", 480, 460, 20, GRAY);
        }

        EndDrawing();
    }

    delete network;
    CloseWindow();
    return 0;
}