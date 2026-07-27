#include <cstdint>
#include <functional>
#include <vector>
#include <queue>
#include <algorithm>
#include <iostream>
#include <random>

enum Direction : uint8_t {
    NORTH = 1 << 0,     // 0b00000001
    EAST = 1 << 1,      // 0b00000010
    SOUTH = 1 << 2,     // 0b00000100
    WEST = 1 << 3,      // 0b00001000
};

struct DirOffset {
    int dx;
    int dy;
    Direction mask;
    Direction opposite;
};

constexpr DirOffset DIRECTIONS[4] = {
    {0, -1, NORTH, SOUTH},
    {1, 0, EAST, WEST},
    {0, 1, SOUTH, NORTH},
    {-1, 0, WEST, EAST}
};

struct Neighbor {
    int x, y;
    DirOffset transition;
};

enum CellMetadata : uint8_t {
    // state data
    VISITED = 1 << 4,   // 0b00010000 - used by generators/solvers
    PATH = 1 << 5,      // 0b00100000 - highlights final solution
    START = 1 << 6,     // 0b01000000 - marks start node
    FINISH = 1 << 7     // 0b10000000 - marks end node
};

static std::string findSymbol(const uint8_t cell) {
    const uint8_t dir = cell & 0x0F; // get only last 4 direction bits

    static constexpr const char*  box_chars[16] = {
        "█", // 0000
        "╵", // 0001
        "╶", // 0010
        "└", // 0011
        "╷", // 0100
        "│", // 0101
        "┌", // 0110
        "├", // 0111
        "╴", // 1000
        "┘", // 1001
        "─", // 1010
        "┴", // 1011
        "┐", // 1100
        "┤", // 1101
        "┬", // 1110
        "┼", // 1111
    };

    return box_chars[dir];
}

class Maze {
public:
    int width, height;

    int start_row, start_col;
    int finish_row, finish_col;

    Maze(int const width, const int height) {
        this->width = width;
        this->height = height;
        this->maze.resize(width * height);

        // set default start
        start_row = 0;
        start_col = 0;
        maze[0] |= START;

        // set default end
        finish_row = height - 1;
        finish_col = width - 1;
        maze[width * (height - 1) + width - 1] |= FINISH;
    }

    void setStart(const int x, const int y) {
        maze[start_row * width + start_col] &= ~START;
        start_row = y;
        start_col = x;
        maze[start_row * width + start_col] |= START;
    }

    void setFinish(const int x, const int y) {
        maze[finish_row * width + finish_col] &= ~FINISH;
        finish_row = y;
        finish_col = x;
        maze[finish_row * width + finish_col] |= FINISH;
    }

    void clearAll() {
        for (uint8_t& c: maze) {
            c &= 0;
        }
    }

    void clearVisited() {
        for (uint8_t& c: maze) {
            c &= ~VISITED;
        }
    }

    void clearPath() {
        for (uint8_t& c: maze) {
            c &= ~PATH;
        }
    }

    // TODO
    void generateMaze(const int strategy, std::function<bool()> on_step) {
        clearAll();

        switch (strategy) {
            case 0: // DFS
                dfsGenerate(on_step);
                break;
            case 1: // kruskal
                kruskalGenerate(on_step);
                break;
            case 2:
                primGenerate(on_step);
                break;
            case 3:
                wilsonGenerate(on_step);
                break;
            case 4:
                recursiveDivisionGenerate(on_step);
            default:
                break;
        }

        // reset visited bit for solver
        clearVisited();
    }

    // TODO
    void solveMaze(int strategy, std::function<bool()> on_step) {
        clearPath();
        clearVisited();

        switch (strategy) {
            case 0: // BFS
                bfsSolve(on_step);
                break;
            case 1: // DFS
                dfsSolve(on_step);
                break;
            default:
                break;
        }
    }

    friend std::ostream& operator<<(std::ostream& os, const Maze m) {
        for (int y = 0; y < m.height; y++) {
            for (int x = 0; x < m.width; x++) {
                os << findSymbol(m.maze[m.at(x, y)]);
            }
            os << std::endl;
        }

        return os;
    }

    uint8_t getCell(const int x, const int y) {
        return maze[at(x, y)];
    }

private:
    std::vector<uint8_t> maze;

    // helper functions
    [[nodiscard]] int at(const int x,const  int y) const {
        return y * width + x;
    }

    [[nodiscard]] bool inBounds(const int x, const int y) const {
        return 0 <= x && x < width && 0 <= y && y < height;
    }

    [[nodiscard]] std::vector<Neighbor> getNeighbors(const int x, const int y) const {
        std::vector<Neighbor> neighbors;
        neighbors.reserve(4);

        for (const auto& dir : DIRECTIONS) {
            int nx = x + dir.dx;
            int ny = y + dir.dy;

            if (inBounds(nx, ny)) {
                neighbors.push_back({nx, ny, dir});
            }
        }

        return neighbors;
    }

    // ----- generators -----

    void dfsGenerate(std::function<bool()> on_step) {
            std::random_device rd;
            std::mt19937 g(rd());

            std::vector<std::pair<int, int>> stack;

            stack.emplace_back(start_col, start_row);
            maze[at(start_col, start_row)] |= VISITED; // set start as visited

            while (!stack.empty()) {
                // get element from the stack
                int cx = stack.back().first;
                int cy = stack.back().second;

                auto neighbors = getNeighbors(cx, cy);

                // filter visited neighbors
                std::vector<Neighbor> unvisited;
                for (const auto& n : neighbors) {
                    if (!(maze[at(n.x, n.y)] & VISITED)) {
                        unvisited.push_back(n);
                    }
                }

                if (!unvisited.empty()) {
                    // pick random unvisited neighbor
                    std::uniform_int_distribution<size_t> dist(0, unvisited.size() - 1);
                    auto next = unvisited[dist(g)]; // get random unvisited neighbor

                    maze[at(cx, cy)] |= next.transition.mask; // link current to next cell
                    maze[at(next.x, next.y)] |= next.transition.opposite; // link next to current cell
                    maze[at(next.x, next.y)] |= VISITED; // mark as visited
                    stack.emplace_back(next.x, next.y);
                } else {
                    stack.pop_back();
                }

                // trigger UI callback
                if (on_step && !on_step()) {
                    return; // abort generation
                }
            }
        }

    void kruskalGenerate(std::function<bool()> on_step) {
        std::random_device rd;
        std::mt19937 g(rd());

        std::vector<std::pair<int, int>> walls; // list of walls
        // add vertical walls
        for (int y = 0; y < height; y++) {
            for (int x = 0; x < width - 1; x++) {
                walls.emplace_back(at(x, y), at(x+1, y));
            }
        }
        // add horizontal walls
        for (int y = 0; y < height - 1; y++) {
            for (int x = 0; x < width; x++) {
                walls.emplace_back(at(x, y), at(x, y+1));
            }
        }

        std::shuffle(walls.begin(), walls.end(), g); // shuffle walls

        // create the connected regions
        std::vector<int> parent_set(width * height);
        std::iota(parent_set.begin(), parent_set.end(), 0);

        std::function<int(int)> findSet = [&](int i) {
            if (parent_set[i] == i)
                return i;
            return parent_set[i] = findSet(parent_set[i]);
        };

        int edges_needed = (width * height) - 1;

        // while we have disconnected sets
        while (!walls.empty() && edges_needed > 0) {
            auto c = walls.back();
            walls.pop_back();

            int root_first = findSet(c.first);
            int root_second = findSet(c.second);

            // check if wall divides 2 distinct sets
            if (root_first != root_second) {
                parent_set[root_second] = root_first;
                edges_needed--;

                maze[c.first] |= VISITED;
                maze[c.second] |= VISITED;

                // remove the walls
                if (c.second - c.first == 1) {
                    maze[c.first] |= EAST;
                    maze[c.second] |= WEST;
                }
                else if (c.second - c.first == width){
                    maze[c.first] |= SOUTH;
                    maze[c.second] |= NORTH;
                }

                // trigger UI callback
                if (on_step && !on_step()) {
                    return; // abort generation
                }
            }
        }
    }

    void primGenerate(std::function<bool()> on_step) {
        std::random_device rd;
        std::mt19937 g(rd());

        std::vector<std::pair<int, int>> walls; // list of walls

        // pick a cell
        int c_idx = rand() % (width * height);
        maze[c_idx] |= VISITED;

        // add walls of picked cell to list
        std::vector<Neighbor> neighbors = getNeighbors(c_idx % width, c_idx / width);
        for (const auto n : neighbors) {
            walls.emplace_back(c_idx, at(n.x, n.y)); // (visited, unvisited) pair
        }

        // while we have disconnected sets
        while (!walls.empty()) {
            auto c = walls.back();
            walls.pop_back();

            // check if wall is between a visited and unvisited cell
            if (!(c.second & VISITED)) {
                maze[c.second] |= VISITED;

                // remove the walls
                if (c.second - c.first == 1) {
                    maze[c.first] |= EAST;
                    maze[c.second] |= WEST;
                } else if (c.first - c.second == 1) {
                    maze[c.first] |= WEST;
                    maze[c.second] |= EAST;
                } else if (c.second - c.first == width){
                    maze[c.first] |= SOUTH;
                    maze[c.second] |= NORTH;
                } else if (c.first - c.second == width){
                    maze[c.first] |= NORTH;
                    maze[c.second] |= SOUTH;
                }

                neighbors = getNeighbors(c.second % width, c.second / width);
                for (const auto n : neighbors) {
                    walls.emplace_back(c.second, at(n.x, n.y)); // (visited, unvisited) pair
                }

                // trigger UI callback
                if (on_step && !on_step()) {
                    return; // abort generation
                }
            }
        }
    }

    void wilsonGenerate(std::function<bool()> on_step) {
        // TODO

        // std::random_device rd;
        // std::mt19937 g(rd());
        //
        // std::map<int, int> parents;
        // std::set<int> cells_left;
        // for (int i = 0; i < width * height; i++) {
        //     cells_left.insert(i);
        // }
        //
        // // pick start
        // int c_pos = rand() % cells_left.size();
        // int c = cells_left[c_pos];
        // maze[c] |= VISITED;
        // cells_left.erase(cells_left.begin() + c);
        //
        // while (!cells_left.empty()) {
        //     parents.clear();
        //     // pick random vertex
        //     int n_pos = rand() % cells_left.size();
        //     int n = cells_left[n_pos];
        //     parents[n] = -1;
        //
        //     // perform random walk reaching the visited part
        //      while (!(maze[n] & VISITED)) {
        //          // make random step
        //          auto neighborhood = getNeighbors(n / width, n % width);
        //          int nn_pos = rand() % neighborhood.size();
        //          Neighbor nn = neighborhood[nn_pos];
        //          int nn_idx = at(nn.x, nn.y);
        //          parents[nn_idx] = n;
        //      }
        //
        //     // trace back path and add it
        //     int t = parents[n];
        //     while (t != -1) {
        //         t |= VISITED;
        //         t = parents[t];
        //
        //     }
        //
        //     // trigger UI callback
        //     if (on_step && !on_step()) {
        //         return; // abort generation
        //     }
        // }
    }

    void recursiveDivisionGenerate(std::function<bool()> on_step) {
        // TODO
    }
    // ----------------------

    // solvers
    void bfsSolve(std::function<bool()> on_step) {
        std::queue<std::pair<int, int>> q;

        std::vector<int> parents(width * height, - 1);

        q.emplace(start_col, start_row);
        maze[at(start_col, start_row)] |= VISITED;

        bool path_found = false;

        while (!q.empty()) {
            // get element from the stack
            const int cx = q.front().first;
            const int cy = q.front().second;
            q.pop();

            if (cx == finish_col && cy == finish_row) {
                path_found = true;
                break;
            }

            for (auto& dir : DIRECTIONS) {
                if (maze[at(cx, cy)] & dir.mask) {
                    int nx = cx + dir.dx;
                    int ny = cy + dir.dy;

                    if (inBounds(nx, ny) && !(maze[at(nx, ny)] & VISITED)) {
                        maze[at(nx, ny)] |= VISITED;

                        parents[at(nx, ny)] = at(cx, cy);
                        q.emplace(nx, ny);
                    }
                }
            }

            // trigger UI callback
            if (on_step && !on_step()) {
                return; // abort generation
            }
        }

        if (path_found) {
            int c = at(finish_col, finish_row);
            while (c != at(start_col, start_row)) {
                maze[c] |= PATH;
                c = parents[c];

                if (on_step && !on_step()) return;
            }
            maze[c] |= PATH;
        }
    }

    static void dfsSolve(std::function<bool()> on_step) {
        // TODO
    }

    void dijkstraSolve() {
        // TODO
    }

    void astarSolve() {
        // TODO
    }
};