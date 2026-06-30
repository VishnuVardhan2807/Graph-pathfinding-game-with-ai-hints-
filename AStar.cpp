#include "AStar.h"
#include <queue>
#include <unordered_map>
#include <map>
#include <algorithm>
#include <limits>

int AStar::manhattan(const Pos& a, const Pos& b) {
    return std::abs(a.first - b.first) + std::abs(a.second - b.second);
}

namespace {
struct PQNode {
    int fScore;
    Pos pos;
};
struct PQCompare {
    // STL priority_queue is a max-heap by default; invert for a min-heap on fScore.
    bool operator()(const PQNode& a, const PQNode& b) const {
        return a.fScore > b.fScore;
    }
};

int stepCost(const Grid& g, int r, int c) {
    // Traps cost more to traverse -> A* prefers routes around them.
    return g.isTrap(r, c) ? 5 : 1;
}
} // namespace

AStarResult AStar::findPath(const Grid& grid, const Pos& start, const Pos& goal) {
    AStarResult result;

    std::priority_queue<PQNode, std::vector<PQNode>, PQCompare> openSet;
    std::map<Pos, int> gScore;
    std::map<Pos, Pos> cameFrom;
    std::map<Pos, bool> closed;

    gScore[start] = 0;
    openSet.push({manhattan(start, goal), start});

    const int dr[] = {-1, 1, 0, 0};
    const int dc[] = {0, 0, -1, 1};

    while (!openSet.empty()) {
        Pos current = openSet.top().pos;
        openSet.pop();

        if (closed[current]) continue;
        closed[current] = true;

        if (current == goal) {
            // Reconstruct path
            std::vector<Pos> path;
            Pos p = current;
            while (true) {
                path.push_back(p);
                if (p == start) break;
                p = cameFrom[p];
            }
            std::reverse(path.begin(), path.end());
            result.found = true;
            result.path = path;
            result.cost = static_cast<int>(path.size()) - 1;
            return result;
        }

        for (int d = 0; d < 4; ++d) {
            int nr = current.first + dr[d];
            int nc = current.second + dc[d];
            if (!grid.isWalkable(nr, nc)) continue;
            Pos neighbor{nr, nc};
            if (closed[neighbor]) continue;

            int tentativeG = gScore[current] + stepCost(grid, nr, nc);
            auto it = gScore.find(neighbor);
            if (it == gScore.end() || tentativeG < it->second) {
                gScore[neighbor] = tentativeG;
                cameFrom[neighbor] = current;
                int f = tentativeG + manhattan(neighbor, goal);
                openSet.push({f, neighbor});
            }
        }
    }

    return result; // not found
}
