# Hacker Escape

You are an ethical hacker trapped inside a corporate network after triggering an alarm.

The network is visualized as a graph. To escape you need to:

- Hack servers
- Collect credentials
- Disable firewalls
- Avoid antivirus bots
- Reach the exit node

## How to play

1. Start at the **Gateway** (gold). Nodes you can move to **glow blue**.
2. Find the **Key Server** to download admin credentials.
3. The edges into the **Firewall** are locked (red). With the key they glow **gold** and you can break through.
4. Navigate the maze and reach the **Exit Node**.

### Antivirus bots

- **Orange bots** are patrolling and wander at random.
- If you come within their detection range (2 hops, 3 from level 4) they **spot you**, turn **red** and hunt you down.
- Get far enough away and they lose track of you. The HUD shows whether you are `HIDDEN` or `DETECTED`.
- Bots can't sense you or follow you through a locked firewall.

### Levels

Every cleared level makes the next one harder:

| Level | Network size | Bots | Bot speed | Detection range |
|-------|-------------|------|-----------|-----------------|
| 1–2   | 2 maze columns | 1 | 1.5–1.4 s/step | 2 hops |
| 3–5   | 3–4 maze columns | 2 | 1.3–1.1 s/step | 2–3 hops |
| 6+    | up to 5 maze columns | 3 | down to 0.6 s/step | 3 hops |

Your best cleared level is saved between sessions.

## Controls

| Key | Action |
|-----|--------|
| Left click | Move to a connected node |
| Enter / Space | Next level (after winning) |
| R | New random map on the current level |
| F11 | Toggle fullscreen |

The window can be resized freely and the game scales to fit.

## Building (macOS)

Requires [raylib](https://www.raylib.com/) (`brew install raylib`).

```bash
clang++ -std=c++17 main.cpp -o hacker_escape -I/opt/homebrew/include -L/opt/homebrew/lib -lraylib -framework IOKit -framework Cocoa -framework OpenGL
./hacker_escape
```
