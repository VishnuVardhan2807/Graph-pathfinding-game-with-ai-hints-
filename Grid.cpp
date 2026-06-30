#include "Grid.h"
#include <random>
#include <queue>
#include <sstream>
#include <chrono>

Grid::Grid(int rows, int cols, double wallDensity, double trapDensity, unsigned seed)
    : rows_(rows), cols_(cols), wallDensity_(wallDensity), trapDensity_(trapDensity), seed_(seed) {
    if (seed_ == 0) {
        seed_ = static_cast<unsigned>(
            std::chrono::high_resolution_clock::now().time_since_epoch().count());
    }
}

bool Grid::inBounds(int r, int c) const {
    return r >= 0 && r < rows_ && c >= 0 && c < cols_;
}

bool Grid::isWalkable(int r, int c) const {
    if (!inBounds(r, c)) return false;
    return cells_[r][c] != static_cast<char>(Cell::Wall);
}

bool Grid::isTrap(int r, int c) const {
    if (!inBounds(r, c)) return false;
    return cells_[r][c] == static_cast<char>(Cell::Trap);
}

char Grid::at(int r, int c) const {
    if (!inBounds(r, c)) return static_cast<char>(Cell::Wall);
    return cells_[r][c];
}

bool Grid::hasPath(const Pos& from, const Pos& to) const {
    std::vector<std::vector<bool>> visited(rows_, std::vector<bool>(cols_, false));
    std::queue<Pos> q;
    q.push(from);
    visited[from.first][from.second] = true;
    const int dr[] = {-1, 1, 0, 0};
    const int dc[] = {0, 0, -1, 1};

    while (!q.empty()) {
        Pos cur = q.front(); q.pop();
        if (cur == to) return true;
        for (int d = 0; d < 4; ++d) {
            int nr = cur.first + dr[d];
            int nc = cur.second + dc[d];
            if (isWalkable(nr, nc) && !visited[nr][nc]) {
                visited[nr][nc] = true;
                q.push({nr, nc});
            }
        }
    }
    return false;
}

void Grid::generate() {
    std::mt19937 rng(seed_);
    std::uniform_real_distribution<double> dist(0.0, 1.0);
    std::uniform_int_distribution<int> rowDist(0, rows_ - 1);
    std::uniform_int_distribution<int> colDist(0, cols_ - 1);

    int attempts = 0;
    do {
        cells_.assign(rows_, std::vector<char>(cols_, static_cast<char>(Cell::Floor)));

        for (int r = 0; r < rows_; ++r) {
            for (int c = 0; c < cols_; ++c) {
                double roll = dist(rng);
                if (roll < wallDensity_) {
                    cells_[r][c] = static_cast<char>(Cell::Wall);
                } else if (roll < wallDensity_ + trapDensity_) {
                    cells_[r][c] = static_cast<char>(Cell::Trap);
                }
            }
        }

        start_ = {rowDist(rng), colDist(rng)};
        do {
            exit_ = {rowDist(rng), colDist(rng)};
        } while (exit_ == start_);

        cells_[start_.first][start_.second] = static_cast<char>(Cell::Start);
        cells_[exit_.first][exit_.second]   = static_cast<char>(Cell::Exit);

        ++attempts;
        seed_ = rng(); // reseed if we need to retry
    } while (!hasPath(start_, exit_) && attempts < 200);
}

std::string Grid::render(const Pos& player, const std::vector<Pos>& pathOverlay) const {
    std::vector<std::vector<char>> view = cells_;

    for (const auto& p : pathOverlay) {
        if (inBounds(p.first, p.second) &&
            view[p.first][p.second] == static_cast<char>(Cell::Floor)) {
            view[p.first][p.second] = '*';
        }
    }
    if (inBounds(player.first, player.second)) {
        view[player.first][player.second] = '@';
    }

    std::ostringstream out;
    out << "   ";
    for (int c = 0; c < cols_; ++c) out << (c % 10);
    out << "\n";
    for (int r = 0; r < rows_; ++r) {
        out << (r < 10 ? " " : "") << r << " ";
        for (int c = 0; c < cols_; ++c) out << view[r][c];
        out << "\n";
    }
    out << "Legend: @ player  # wall  T trap  S start  E exit  * A* hint path\n";
    return out.str();
}
