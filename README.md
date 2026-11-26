# Hacker Escape

![Hacker Escape gameplay](docs/demo.gif)

**[Watch the full 1-minute gameplay video](docs/demo.mp4)**

You are an ethical hacker trapped inside a corporate network after triggering an alarm.

The network is visualized as a graph. To escape you need to:

- Hack servers
- Collect credentials
- Disable firewalls
- Avoid antivirus bots
- Reach the exit node

## How to play

The game opens on a **start menu** (Play, How to Play, Sound on/off, Quit). Press **Esc** during a game to pause and return to it.

1. You start at the **Gateway** (the amber node marked **YOU**).
2. The nodes you can move to **glow cyan** and are joined to you by a bright line. Click one to move there.
3. Go to the **Key Server** (marked **KEY**) to pick up the key.
4. The connections into the **Firewall** are locked (rose). Once you have the key they turn **gold** and you can go through.
5. Get through the maze to the **Exit** (green) without a bot landing on you.

A legend at the bottom of the screen explains every colour.

### Antivirus bots

- **Orange bots** are patrolling and wander at random.
- If you come within their detection range (2 hops, 3 from level 4) they **spot you**, turn **red** and hunt you down.
- Get far enough away and they lose track of you. The top-right corner says whether a bot is chasing you.
- **Light blue bots** are frozen by an EMP, and **pink bots** are chasing a decoy.
- Bots can't sense you or follow you through a locked firewall.

### Tools

You start with **1 EMP** and **1 Decoy**. Unused charges carry over to the next level (max 3 of each).

- **EMP (press E):** freezes every bot within 2 steps of you for 3 seconds and makes them forget where you are.
  If no bot is close enough, the EMP isn't used up.
- **Decoy (right-click a node):** for 5 seconds every bot that can reach it heads for the decoy instead of you.
  A bot that reaches the decoy destroys it.
- **Data Caches** (violet nodes marked **+1**) are hidden in the maze. Visit one to get an extra EMP or Decoy.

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
| Left click | Move to a glowing (connected) node / press menu buttons |
| Right click | Place a decoy on a node |
| E | Fire an EMP |
| Enter / Space | Next level (after winning) |
| R | New random map on the current level |
| M | Sound on / off |
| Esc | Pause and open the menu (on the menu: quit) |
| F11 | Toggle fullscreen |

You and the bots glide smoothly between nodes, and retro sound effects play for moves, the key, the firewall, EMPs, decoys, being spotted, getting caught and winning. The sounds are generated in code, so there are no audio files.

The window can be resized freely and the game scales to fit. It renders at 2x resolution, so it stays sharp on Retina screens.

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
