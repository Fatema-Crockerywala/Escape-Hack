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
2. Click a glowing node to **hack** into it. A green ring fills up while you hack, and you move when it's full.
   The number inside each node is how long that takes (0.4-0.9s for most nodes, 1.5s for the Firewall).
   Moving back into a node you already hacked is almost instant. Click your own node to cancel a hack.
3. Find the **Key Server** to pick up the key.
4. The connections into the **Firewall** are locked (red). With the key they glow **gold** and you can break through.
5. Navigate the maze and reach the **Exit Node**.

### Antivirus bots

- **Orange bots** are patrolling and wander at random.
- If you come within their detection range (2 hops, 3 from level 4) they **spot you**, turn **red** and hunt you down.
- Get far enough away and they lose track of you. The top-right corner says whether a bot is chasing you.
- **Blue bots** are frozen by an EMP, and **pink bots** are chasing a decoy.
- Bots can't sense you or follow you through a locked firewall.

### Tools

You start with **1 EMP** and **1 Decoy**. Unused charges carry over to the next level (max 3 of each).

- **EMP (press E):** freezes every bot within 2 steps of you for 3 seconds and makes them forget where you are.
  If no bot is close enough, the EMP isn't used up.
- **Decoy (right-click a node):** for 5 seconds every bot that can reach it heads for the decoy instead of you.
  A bot that reaches the decoy destroys it.
- **Data Caches** (teal nodes marked **+1**) are hidden in the maze. Hack one to get an extra EMP or Decoy.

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
| Left click | Hack into a connected node (click your own node to cancel) |
| Right click | Place a decoy on a node |
| E | Fire an EMP |
| Enter / Space | Next level (after winning) |
| R | New random map on the current level |
| F11 | Toggle fullscreen |

The window can be resized freely and the game scales to fit.

## Building (macOS)

Requires [raylib](https://www.raylib.com/) (`brew install raylib`).

Run it from the project folder (or keep the `fonts/` folder next to the executable).

```bash
clang++ -std=c++17 main.cpp -o hacker_escape -I/opt/homebrew/include -L/opt/homebrew/lib -lraylib -framework IOKit -framework Cocoa -framework OpenGL
./hacker_escape
```

## Credits

Text uses the [Poppins](https://github.com/itfoundry/Poppins) font by the Poppins Project Authors,
licensed under the SIL Open Font License (see `fonts/OFL.txt`).
