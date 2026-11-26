#pragma once
#include "Node.h"
#include <vector>
#include <queue>
#include <cstdlib>

// An antivirus bot that patrols the network at random until the player comes
// within `detectionRange` hops, then hunts them down along the shortest path.
class AntivirusBot {
public:
    Node* currentNode = nullptr;
    Node* previousNode = nullptr;

    float timer = 0.0f;
    bool isActive = false;   // false until the initial delay has passed
    bool isChasing = false;  // true while the bot has the player in range
    bool isLured = false;    // true while heading for a decoy
    float frozenTimer = 0.0f; // > 0 while disabled by an EMP

    // Smooth movement: the bot glides from animFrom to its node as animT goes 0 -> 1
    Vector2 animFrom = {0, 0};
    float animT = 1.0f;

    float initialDelay;
    float moveInterval;
    int detectionRange;

    AntivirusBot(Node* startNode, float interval, int range, float delay = 2.0f)
        : currentNode(startNode), initialDelay(delay), moveInterval(interval), detectionRange(range) {}

    // Returns true ONLY on the frame the bot takes a step.
    // `lureNode` is an active decoy (or nullptr); reachable decoys override everything else.
    // `justSpotted` is set when the bot switches from patrolling to chasing.
    bool update(Node* playerNode, Node* lureNode, const std::vector<Node*>& allNodes, float deltaTime, bool& justSpotted) {
        justSpotted = false;

        if (frozenTimer > 0.0f) {
            frozenTimer -= deltaTime;
            if (frozenTimer < 0.0f) frozenTimer = 0.0f;
            return false;
        }

        timer += deltaTime;

        float wait = isActive ? moveInterval : initialDelay;
        if (timer < wait) return false;
        timer -= wait;
        isActive = true;

        isLured = false;
        if (lureNode && lureNode != currentNode &&
            getGraphDistance(currentNode, lureNode, allNodes) < 99999) {
            isLured = true;
            isChasing = false;
            stepToward(lureNode, allNodes);
            return true;
        }

        int dist = getGraphDistance(currentNode, playerNode, allNodes);
        if (!isChasing && dist <= detectionRange) {
            isChasing = true;
            justSpotted = true;
        } else if (isChasing && dist > detectionRange + 1) {
            isChasing = false; // Lost track of the player
        }

        if (isChasing) stepToward(playerNode, allNodes);
        else patrol();
        return true;
    }

    // EMP hit: the bot stops for `seconds` and forgets where the player was
    void freeze(float seconds) {
        frozenTimer = seconds;
        isChasing = false;
        isLured = false;
        timer = 0.0f;
    }

    bool isFrozen() const { return frozenTimer > 0.0f; }

    void tickAnimation(float deltaTime) {
        float duration = moveInterval * 0.4f < 0.3f ? moveInterval * 0.4f : 0.3f;
        animT += deltaTime / duration;
        if (animT > 1.0f) animT = 1.0f;
    }

    // Where to draw the bot this frame (eased glide between nodes)
    Vector2 drawPosition() const {
        float e = animT * animT * (3.0f - 2.0f * animT);
        Vector2 to = currentNode->position;
        return {animFrom.x + (to.x - animFrom.x) * e, animFrom.y + (to.y - animFrom.y) * e};
    }

    float timeUntilMove() const {
        float t = (isActive ? moveInterval : initialDelay) - timer;
        return t < 0.0f ? 0.0f : t;
    }

private:
    void moveTo(Node* next) {
        animFrom = drawPosition();
        animT = 0.0f;
        previousNode = currentNode;
        currentNode = next;
    }

    // Wander to a random unlocked neighbour, avoiding doubling back unless stuck.
    void patrol() {
        std::vector<Node*> options;
        for (Edge* edge : currentNode->neighbors) {
            if (!edge->locked && edge->target != previousNode) options.push_back(edge->target);
        }
        if (options.empty()) {
            for (Edge* edge : currentNode->neighbors) {
                if (!edge->locked) options.push_back(edge->target);
            }
        }
        if (!options.empty()) moveTo(options[rand() % options.size()]);
    }

    void stepToward(Node* playerNode, const std::vector<Node*>& allNodes) {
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

        if (bestNeighbor) moveTo(bestNeighbor);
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
