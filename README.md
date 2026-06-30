# Graph Pathfinding Game with AI Hints

C++ terminal dungeon game on a procedurally generated grid. The player
navigates from **S**tart to **E**xit avoiding walls (`#`) and traps (`T`).
An AI companion runs A* with the Manhattan heuristic to compute the optimal
remaining path, and after each wrong move calls the Gemini Flash API with
the current grid state to generate a short narrative hint.

## Project layout

```
pathgame/
├── include/
│   ├── Grid.h          # procedural grid + ASCII rendering
│   ├── AStar.h          # A* pathfinding (priority_queue / min-heap)
│   └── GeminiClient.h    # Gemini Flash API hint generation
├── src/
│   ├── Grid.cpp
│   ├── AStar.cpp
│   ├── GeminiClient.cpp
│   └── main.cpp          # game loop / agent loop
├── Makefile
└── README.md
```

## Core features implemented

- Procedural dungeon grid with walls and traps, regenerated until a valid
  Start→Exit path exists (BFS reachability check).
- Real-time player movement (`w`/`a`/`s`/`d`) with ASCII grid render each turn.
- A* pathfinding with Manhattan distance heuristic, built on `std::priority_queue`
  as a min-heap.
- Agent re-runs A* after every player move to recompute the residual path.
- Gemini generates a contextual narrative hint whenever the player deviates
  from the optimal next step.
- Hint urgency adapts: **calm** when far from the exit, **urgent** when
  closer, **critical** when very close or surrounded by traps.
- Score: player moves taken vs. A* optimal move count (efficiency %).
- Final run log (path taken, hints given, score) saved to `run_log.txt`.

## Agentic AI loop (per turn)

```
perceive player position
   -> compute A* residual path (Manhattan heuristic)
   -> if move was wrong: build Gemini prompt with grid state + remaining path
   -> parse narrative hint from Gemini response
   -> display hint to player, tone scaled by urgency
```

If no API key is configured, or the API call fails, the game falls back to a
local rule-based hint generator so it still runs end-to-end offline.

## Build instructions

### Prerequisites
- g++ with C++17 support
- libcurl development headers (`libcurl4-openssl-dev` on Debian/Ubuntu)

```bash
sudo apt-get install libcurl4-openssl-dev   # if not already installed
```

### Build

```bash
make
```

### Set your Gemini API key (optional but recommended)

Get a key from Google AI Studio, then:

```bash
export GEMINI_API_KEY="your_key_here"
```

### Run

```bash
make run
# or directly:
./pathgame
```

## Sample session

```
   0123456789012345
 0 ..#...T.........
 1 .@..#.......#...
 2 ...#......T.....
 3 ......#.........
 ...
Moves so far: 0 | Optimal: 11
Your move (w/a/s/d, q to quit): d

[AI Companion] You've got time. Try heading east toward the exit.
```

## Possible extensions for the mid-review demo

- Render the A* trace diagram (`*` overlay) as a separate exportable image.
- Add a difficulty setting that scales wall/trap density.
- Track and plot wrong-move count over multiple runs for the final report.
