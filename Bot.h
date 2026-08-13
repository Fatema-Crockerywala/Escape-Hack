#pragma once
#include "Node.h"
#include <vector>
#include <queue>

class AntivirusBot {
public:
    Node* currentNode = nullptr;
    
    // Timer variables
    float timer = 0.0f;
    bool isActive = false;
    float initialDelay = 1.0f; // Only 1 second before it wakes up!
    float moveInterval = 1.0f; // Bot steps every 1 second!

    AntivirusBot(Node* startNode) {
        currentNode = startNode;
    }

    // Returns true ONLY on the exact frame the bot takes a step
    bool update(Node* playerNode, const std::vector<Node*>& allNodes, float deltaTime) {
        timer += deltaTime;

        if (!isActive) {
            // Initial 1-second countdown
            if (timer >= initialDelay) {
                isActive = true;
                timer = 0.0f; 
                stepTowardPlayer(playerNode, allNodes);
                return true;
            }
        } else {
            // Recurring fast countdown
            if (timer >= moveInterval) {
                timer -= moveInterval; 
                stepTowardPlayer(playerNode, allNodes);
                return true;
            }
        }
        return false;
    }

private:
    void stepTowardPlayer(Node* playerNode, const std::vector<Node*>& allNodes) {
        if (!currentNode || !playerNode) return;
        if (currentNode == playerNode) return;

        Node* bestNeighbor = nullptr;
        int minDistance = 99999;

        for (Edge* edge : currentNode->neighbors) {
            if (edge->locked) continue;

            int dist = getGraphDistance(edge->target, playerNode, allNodes);
            if (dist < minDistance) {
                minDistance = dist;
                bestNeighbor = edge->target;
            }
        }

        if (bestNeighbor) {
            currentNode = bestNeighbor;
        }
    }

    int getGraphDistance(Node* start, Node* target, const std::vector<Node*>& allNodes) {
        if (start == target) return 0;

        std::vector<int> distances(allNodes.size(), -1);
        std::queue<Node*> q;

        q.push(start);
        distances[start->id] = 0;

        while (!q.empty()) {
            Node* current = q.front();
            q.pop();

            if (current == target) {
                return distances[current->id];
            }

            for (Edge* edge : current->neighbors) {
                if (edge->locked) continue;

                Node* neighbor = edge->target;
                if (distances[neighbor->id] == -1) {
                    distances[neighbor->id] = distances[current->id] + 1;
                    q.push(neighbor);
                }
            }
        }
        return 99999;
    }
};