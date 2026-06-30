#include "Grid.h"
#include "AStar.h"
#include "GeminiClient.h"

#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <chrono>
#include <ctime>

namespace {

int trapsAdjacent(const Grid& grid, const Pos& p) {
    int count = 0;
    const int dr[] = {-1, 1, 0, 0};
    const int dc[] = {0, 0, -1, 1};
    for (int d = 0; d < 4; ++d) {
        if (grid.isTrap(p.first + dr[d], p.second + dc[d])) ++count;
    }
    return count;
}

std::string timestamp() {
    auto now = std::chrono::system_clock::now();
    std::time_t t = std::chrono::system_clock::to_time_t(now);
    char buf[64];
    std::strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", std::localtime(&t));
    return std::string(buf);
}

} // namespace

int main() {
    std::cout << "=== Graph Pathfinding Game with AI Hints ===\n";
    std::cout << "Move with W/A/S/D, Q to quit.\n\n";

    int rows = 10, cols = 16;
    Grid grid(rows, cols, /*wallDensity=*/0.20, /*trapDensity=*/0.08);
    grid.generate();

    Pos player = grid.start();
    const Pos exit = grid.exit();

    GeminiClient gemini;
    if (!gemini.isConfigured()) {
        std::cout << "[Note] GEMINI_API_KEY not set - using local fallback hints.\n\n";
    }

    // Initial optimal path, used later to compute the score.
    AStarResult initialPath = AStar::findPath(grid, player, exit);
    if (!initialPath.found) {
        std::cerr << "No path exists between start and exit. Regenerate and try again.\n";
        return 1;
    }
    int optimalMoveCount = initialPath.cost;

    int playerMoveCount = 0;
    int wrongMoveCount = 0;
    std::vector<std::string> runLog;
    runLog.push_back("Run started: " + timestamp());
    runLog.push_back("Grid: " + std::to_string(rows) + "x" + std::to_string(cols) +
                      "  Optimal moves: " + std::to_string(optimalMoveCount));

    AStarResult currentPath = initialPath;

    while (player != exit) {
        std::cout << grid.render(player, currentPath.path) << "\n";
        std::cout << "Moves so far: " << playerMoveCount
                  << " | Optimal: " << optimalMoveCount << "\n";
        std::cout << "Your move (w/a/s/d, q to quit): ";

        char input;
        if (!(std::cin >> input)) break;
        input = static_cast<char>(tolower(input));
        if (input == 'q') {
            std::cout << "Quitting...\n";
            runLog.push_back("Player quit at " + timestamp());
            break;
        }

        Pos next = player;
        if (input == 'w') next.first -= 1;
        else if (input == 's') next.first += 1;
        else if (input == 'a') next.second -= 1;
        else if (input == 'd') next.second += 1;
        else {
            std::cout << "Invalid input. Use w/a/s/d/q.\n\n";
            continue;
        }

        if (!grid.isWalkable(next.first, next.second)) {
            std::cout << "That way is blocked by a wall!\n\n";
            continue;
        }

        // Determine whether this move matches the A*-optimal next step.
        bool isOptimalMove = (currentPath.found && currentPath.path.size() > 1 &&
                               currentPath.path[1] == next);

        player = next;
        ++playerMoveCount;

        std::ostringstream logLine;
        logLine << "Move " << playerMoveCount << ": -> (" << player.first << ","
                << player.second << ")" << (grid.isTrap(player.first, player.second) ? " [TRAP]" : "");

        if (player == exit) {
            runLog.push_back(logLine.str() + " -- reached exit!");
            break;
        }

        // Agent loop: perceive -> recompute A* -> (maybe) consult Gemini -> display.
        currentPath = AStar::findPath(grid, player, exit);

        if (!isOptimalMove) {
            ++wrongMoveCount;
            int remainingDist = currentPath.found ? currentPath.cost
                                                    : AStar::manhattan(player, exit);
            int nearbyTraps = trapsAdjacent(grid, player);
            Urgency urgency = GeminiClient::computeUrgency(remainingDist, nearbyTraps);

            std::string hint = gemini.getHint(grid, player, exit, currentPath, urgency, wrongMoveCount);

            std::cout << "\n[AI Companion] " << hint << "\n\n";
            logLine << " -- wrong move, hint given: \"" << hint << "\"";
        }

        runLog.push_back(logLine.str());
    }

    // Final scoring and log file.
    std::cout << "\n=== Run Summary ===\n";
    if (player == exit) {
        std::cout << "You reached the exit in " << playerMoveCount << " moves.\n";
        std::cout << "Optimal path length: " << optimalMoveCount << " moves.\n";
        double efficiency = optimalMoveCount > 0
            ? (100.0 * optimalMoveCount / playerMoveCount) : 100.0;
        std::cout << "Efficiency score: " << efficiency << "%\n";
        std::cout << "Wrong moves (hints triggered): " << wrongMoveCount << "\n";

        runLog.push_back("Final: player_moves=" + std::to_string(playerMoveCount) +
                          " optimal_moves=" + std::to_string(optimalMoveCount) +
                          " wrong_moves=" + std::to_string(wrongMoveCount) +
                          " efficiency=" + std::to_string(efficiency) + "%");
    } else {
        std::cout << "Run ended before reaching the exit.\n";
    }
    runLog.push_back("Run ended: " + timestamp());

    std::ofstream logFile("run_log.txt");
    if (logFile.is_open()) {
        for (auto& line : runLog) logFile << line << "\n";
        logFile.close();
        std::cout << "Run log saved to run_log.txt\n";
    } else {
        std::cerr << "Could not save run log.\n";
    }

    return 0;
}
