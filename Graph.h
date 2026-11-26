#pragma once
#include "Node.h"
#include <vector>
#include <string>

class NetworkGraph {
public:
    std::vector<Node*> nodes;
    Node* playerNode = nullptr;
    bool hasCredentialsCollected = false;
    bool gameOver = false;
    bool gameWon = false;
    std::string consoleLog = "SYSTEM INITIALIZED.";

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
                        consoleLog = "ACCESS DENIED: Firewall locked! Credentials required.";
                        return false; 
                    }
                }

                playerNode = targetNode;
                playerNode->hacked = true;
                consoleLog = bypassedFirewall
                    ? "SUCCESS: Firewall bypassed using credentials! Hacked node: " + playerNode->name
                    : "Hacked node: " + playerNode->name;

                if (playerNode->hasCredentials) {
                    hasCredentialsCollected = true;
                    playerNode->hasCredentials = false;
                    consoleLog = "ACQUIRED: Admin Credentials downloaded!";
                }

                if (playerNode->name == "Exit Node") {
                    gameWon = true;
                    consoleLog = "ESCAPE COMPLETE: Mission successful!";
                }

                return true;
            }
        }
        if (targetNode != playerNode) {
            consoleLog = "NO ROUTE: That node isn't connected to your position.";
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