#pragma once
#include "Node.h"
#include <vector>
#include <string>
#include <queue>

enum class MoveCheck { Ok, NotConnected, LockedNoKey };

class NetworkGraph {
public:
    std::vector<Node*> nodes;
    Node* playerNode = nullptr;
    bool hasCredentialsCollected = false;
    bool gameOver = false;
    bool gameWon = false;
    std::string consoleLog = "Ready.";

    void addNode(int id, std::string name, Vector2 pos, bool firewall = false, bool credentials = false) {
        Node* node = new Node{id, name, pos, false, firewall, credentials, {}};
        nodes.push_back(node);
        if (nodes.size() == 1) {
            playerNode = node;
            playerNode->hacked = true;
        }
    }

    void addEdge(int id1, int id2, bool locked = false) {
        Node* n1 = getNode(id1);
        Node* n2 = getNode(id2);
        if (n1 && n2 && n1 != n2) {
            for (Edge* e : n1->neighbors) {
                if (e->target == n2) return; // Already connected
            }
            n1->neighbors.push_back(new Edge{n2, locked});
            n2->neighbors.push_back(new Edge{n1, locked});
        }
    }

    Node* getNode(int id) {
        for (Node* n : nodes) {
            if (n->id == id) return n;
        }
        return nullptr;
    }

    // Can the player start hacking towards this node?
    MoveCheck checkMove(Node* targetNode) {
        if (!playerNode || targetNode == playerNode) return MoveCheck::NotConnected;
        for (Edge* edge : playerNode->neighbors) {
            if (edge->target == targetNode) {
                if (edge->locked && !hasCredentialsCollected) return MoveCheck::LockedNoKey;
                return MoveCheck::Ok;
            }
        }
        return MoveCheck::NotConnected;
    }

    // Hop distance from `from` to every node over unlocked edges (-1 = unreachable), indexed by node id
    std::vector<int> hopDistances(Node* from) {
        std::vector<int> dist(nodes.size(), -1);
        std::queue<Node*> q;
        dist[from->id] = 0;
        q.push(from);
        while (!q.empty()) {
            Node* cur = q.front();
            q.pop();
            for (Edge* e : cur->neighbors) {
                if (e->locked || dist[e->target->id] != -1) continue;
                dist[e->target->id] = dist[cur->id] + 1;
                q.push(e->target);
            }
        }
        return dist;
    }

    bool movePlayer(Node* targetNode) {
        if (gameOver || gameWon || !playerNode) return false;

        for (Edge* edge : playerNode->neighbors) {
            if (edge->target == targetNode) {
                bool bypassedFirewall = false;
                if (edge->locked) {
                    if (hasCredentialsCollected) {
                        edge->locked = false;
                        for (Edge* revEdge : targetNode->neighbors) {
                            if (revEdge->target == playerNode) revEdge->locked = false;
                        }
                        bypassedFirewall = true;
                    } else {
                        consoleLog = "This connection is locked. Find the Key Server first.";
                        return false; 
                    }
                }

                playerNode = targetNode;
                playerNode->hacked = true;
                consoleLog = bypassedFirewall
                    ? "You used the key to unlock the firewall! You're now in " + playerNode->name + "."
                    : "You're now in " + playerNode->name + ".";

                if (playerNode->hasCredentials) {
                    hasCredentialsCollected = true;
                    playerNode->hasCredentials = false;
                    consoleLog = "You got the key! Red (locked) connections can now be opened.";
                }

                if (playerNode->name == "Exit Node") {
                    gameWon = true;
                    consoleLog = "You reached the exit and escaped!";
                }

                return true;
            }
        }
        if (targetNode != playerNode) {
            consoleLog = "You can only move to nodes connected to yours (the glowing ones).";
        }
        return false;
    }

    ~NetworkGraph() {
        for (Node* n : nodes) {
            for (Edge* e : n->neighbors) delete e;
            delete n;
        }
    }
};