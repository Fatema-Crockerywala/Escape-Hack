#pragma once
#include <string>
#include <vector>
#include <raylib.h>

struct Node; // Forward declaration

struct Edge {
    Node* target;
    bool locked = false;
};

struct Node {
    int id;
    std::string name;
    Vector2 position;
    bool hacked = false;
    bool hasFirewall = false;
    bool hasCredentials = false;
    std::vector<Edge*> neighbors;
    float hackTime = 0.5f;  // Seconds needed to break into this node
    bool hasCache = false;  // Data Cache: grants a tool charge when hacked
};