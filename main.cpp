#include <iostream>
#include <string>
#include <vector>
#include <set>
#include <cmath>
#include <map>
#include <random>
#include <thread>

#include "ftxui/screen/terminal.hpp"
#include "ftxui/component/component.hpp"
#include "ftxui/component/screen_interactive.hpp"
#include "ftxui/dom/elements.hpp"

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
                wilsonGenerate(on_step);
                break;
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
    [[nodiscard]] size_t at(const int x,const  int y) const {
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
        int num_sets = width * height;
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

    void primGenerate() {

    }

    void wilsonGenerate(std::function<bool()> on_step) {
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

    void aldousBroderGenerate() {

    }

    void recursiveDivisionGenerate() {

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
            int cx = q.front().first;
            int cy = q.front().second;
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

    }

    void dijkstraSolve() {

    }

    void astarSolve() {

    }
};

struct AppState {
    // maze & viewport state
    int camera_x = 25;
    int camera_y = 25;

    int selected_gen_algo = 0;
    int selected_solve_algo = 0;

    Maze m = Maze(50, 50);

    // playback state
    std::atomic<bool> is_generating{false};
    std::atomic<bool> is_solving{false};
    std::atomic<bool> is_paused{false};
    std::atomic<bool> stop_requested{false};
    int animation_speed_ms = 10;

    int tick = 0;
};

using namespace ftxui;

const Color RED = Color::RGB(237, 93, 71);
const Color BLUE = Color::RGB(0, 158, 241);
const Color GREEN = Color::RGB(84, 202, 114);
const Color MAGENTA = Color::RGB(189, 138, 230);
const Color DEFAULT = Color::RGB(139, 148, 158);

static Element renderMazeCell(const int x, const int y, AppState& state) {
    // determine symbol
    Element cell_element;
    const bool is_start = state.m.start_col == x && state.m.start_row == y;
    const bool is_finish = state.m.finish_col == x && state.m.finish_row == y;

    if (is_start) cell_element = text("⌖") | bold;
    else if (is_finish) cell_element = text("⚑") | bold;
    else cell_element = text(findSymbol(state.m.getCell(x, y))) | bold;

    // apply color
    if (state.camera_x == x && state.camera_y == y) return cell_element | color(Color::Black) | bgcolor(GREEN);

    if (is_start || is_finish) return cell_element | color(RED);
    if (state.m.getCell(x,y) & PATH) return cell_element | color(RED);
    if (state.m.getCell(x, y) & VISITED) return cell_element | color(BLUE);

    return cell_element;
}

int main() {
    auto screen = ScreenInteractive::TerminalOutput();
    AppState state;

    // strings for selectors
    const std::vector<std::string> gen_algorithms = {
        "DFS",
        "Kruskal's Algorithm",
        "Wilson's Algorithm"
    };
    const std::vector<std::string> solve_algorithms = {
        "BFS",
        "DFS",
        "Dijkstra's Algorithm",
        "A* Algorithm"
    };

    std::string width_str = std::to_string(state.m.width);
    std::string height_str = std::to_string(state.m.height);

    // ----- UI components -----
    // maze width & height input fields
    Component input_width = Input(&width_str, "Width");
    Component input_height = Input(&height_str, "Height");

    // algorithm radiobox selectors for maze generation and solving
    Component radio_gen = Radiobox(&gen_algorithms, &state.selected_gen_algo);
    Component radio_solve = Radiobox(&solve_algorithms,&state.selected_solve_algo);

    // button for maze generation
    Component btn_gen = Button(" Generate ", [&] {
        if (state.is_generating) return;

        try {
            // prevent segmentation faults
            const int w = std::max(2, std::stoi(width_str));
            const int h = std::max(2, std::stoi(height_str));

            state.camera_x = w/2;
            state.camera_y = h/2;

            width_str = std::to_string(w);
            height_str = std::to_string(h);

            state.m = Maze(w, h);

            // reset state
            state.is_generating = true;
            state.stop_requested = false;
            state.is_paused = false;

            // launch background thread
            std::thread([&]() {
                // define callback
                auto step_callback = [&]() -> bool {
                    if (state.stop_requested) return false;

                    while (state.is_paused) {
                        std::this_thread::sleep_for(std::chrono::milliseconds(50));
                        if (state.stop_requested) return false;
                    }

                    // tell UI to redraw
                    state.tick++;
                    screen.Post(Event::Custom);

                    // apply slider delay
                    if (state.animation_speed_ms > 0) {
                        std::this_thread::sleep_for(std::chrono::milliseconds(state.animation_speed_ms));
                    }

                    return true;
                };

                state.m.generateMaze(state.selected_gen_algo, step_callback);
                state.is_generating = false;
                state.is_solving = false;
                screen.Post(Event::Custom);
            }).detach();

        } catch (const std::exception& e) {
            width_str = std::to_string(state.m.width);
            height_str = std::to_string(state.m.height);
        }
    }) | color(BLUE);

    // button to solve maze
    Component btn_solve = Button(" Solve ", [&] {
        if (state.is_generating || state.is_solving) return;

        state.is_solving = true;
        state.stop_requested = false;
        state.is_paused = false;

        std::thread([&]() {
            // define callback
            auto step_callback = [&]() -> bool {
                if (state.stop_requested) return false;

                while (state.is_paused) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(50));
                    if (state.stop_requested) return false;
                }

                // tell UI to redraw
                state.tick++;
                screen.Post(Event::Custom);

                // apply slider delay
                if (state.animation_speed_ms > 0) {
                    std::this_thread::sleep_for(std::chrono::milliseconds(state.animation_speed_ms));
                }

                return true;
            };

            state.m.solveMaze(state.selected_solve_algo, step_callback);

            state.is_generating = false;
            state.is_solving = false;
            screen.Post(Event::Custom);
        }).detach();
    }) | color(MAGENTA);

    // slider to control the speed of generating and solving the maze
    Component slider_speed = Slider("Delay (ms):", &state.animation_speed_ms, 0, 100, 1);

    std::string pause_label = " PAUSE ";
    Component btn_pause = Button(&pause_label, [&] {
        if (!state.is_generating && !state.is_solving) return; // ignore if maze is currently generated

        state.is_paused = !state.is_paused;
        pause_label = state.is_paused ? "RESUME" : "PAUSE";
    }) | color(RED);

    Component btn_stop = Button(" STOP ", [&] {
        if (!state.is_generating && !state.is_solving) return;

        state.stop_requested = true;
        state.is_paused = false;
        pause_label = " PAUSE ";
    }) | color(RED);
    // -------------------------


    // container graph for events
    auto right_panel = Container::Vertical({
        input_width,
        input_height,
        radio_gen,
        btn_gen,
        slider_speed,
        btn_pause,
        btn_stop,
        radio_solve,
        btn_solve,
    });

    auto global_keyboard_handler = CatchEvent(right_panel, [&](Event event) {
        if (event == Event::ArrowUp || event == Event::Character('w')) state.camera_y--;
        if (event == Event::ArrowDown || event == Event::Character('s')) state.camera_y++;
        if (event == Event::ArrowLeft || event == Event::Character('a')) state.camera_x--;
        if (event == Event::ArrowRight || event == Event::Character('d')) state.camera_x++;
        if (event == Event::Character('n')) {state.m.setStart(state.camera_x, state.camera_y);}
        if (event == Event::Character('m')) {state.m.setFinish(state.camera_x, state.camera_y);}
        if (event == Event::Character('q')) screen.ExitLoopClosure()();
        if (event == Event::Character(' ')) {
            if (state.is_generating || state.is_solving) {
                state.is_paused = !state.is_paused;
                pause_label = state.is_paused ? "RESUME" : "PAUSE";
                return true;
            }
        }

        state.camera_x = std::clamp(state.camera_x, 0, state.m.width - 1);
        state.camera_y = std::clamp(state.camera_y, 0, state.m.height -1);

        return false;
    });

    // layout render engine
    auto renderer = Renderer(global_keyboard_handler, [&] {
       auto terminal_size = Terminal::Size();
        int view_width = std::max(10, terminal_size.dimx - 41);
        int view_height = std::max(10, terminal_size.dimy - 5);

        int radius_x = view_width / 2;
        int radius_y = view_height / 2;

       Elements view_rows;
        for (int y = state.camera_y - radius_y; y <= state.camera_y + radius_y; y++) {
            Elements view_cols;
            for (int x = state.camera_x - radius_x; x <= state.camera_x + radius_x; x++) {
                if (0 <= x && x < state.m.width && 0 <= y && y < state.m.height) {
                    view_cols.push_back(renderMazeCell(x, y, state));
                } else {
                    view_cols.push_back(text(" "));
                }
            }
            view_rows.push_back(hbox(std::move(view_cols)));
        }

        auto left_viewport = vbox(std::move(view_rows)) | borderRounded | center;

        // ----- header -----
        auto header = hbox({
            text(" MAZE MADNESS ") | color(RED) | bold
        });
        // ------------------

        // ----- footer -----
        auto footer = hbox({
            text(" WASD/Arrows ") | color(RED), text("Pan Viewport  "),
            text(" ^q ") | color(RED), text("Quit  "),
            text(" ^n ") | color(RED), text("Set Start"  ),
            text(" ^m ") | color(RED), text("Set Finish  "),
            text(" Space ") | color(RED) , text("Pause/Resume ")
        }) | dim | center;
        // ------------------

        // ----- control panel -----
        Element gen_title = text(" Generation Engine ") | color(BLUE);
        if (state.is_generating) {
            gen_title = hbox({gen_title, spinner(15, state.tick) | color(Color::Yellow), text(" ")});
        }

        auto generator_panel = window(
            gen_title | bold,
            vbox({
                hbox({text("W: "), input_width->Render(), text(" H: "), input_height->Render()}),
                separatorLight(),
                radio_gen->Render(),
                separatorLight(),
                btn_gen->Render() | center,
            }) | color(DEFAULT)
        ) | color(BLUE);

        Element sol_title = text(" Solving Engine ") | color(MAGENTA);
        if (state.is_solving) {
            sol_title = hbox({sol_title, spinner(15, state.tick) | color(Color::Yellow), text(" ")});
        }

        auto solver_panel = window(
            sol_title| bold,
            vbox({
                radio_solve->Render(),
                separatorLight(),
                btn_solve->Render() | center
            }) | color(DEFAULT)
        ) | color(MAGENTA);

        auto playback_panel = window(text(" Playback "),
            vbox({
                slider_speed->Render(),
                hbox({
                    btn_pause->Render() | flex,
                    text(" "),
                    btn_stop->Render() | flex
                }) | center
            }) | color(DEFAULT)
        ) | color(RED);
        // -------------------------

        return vbox({
            header | center,
            separatorEmpty(),
            hbox({
                window(text(" Viewport ") | color(GREEN), left_viewport | color(DEFAULT)) | flex | color(GREEN),

                vbox({
                    generator_panel,
                    solver_panel,
                    playback_panel
                }) | size(WIDTH, EQUAL, 40)
            }) | flex,
            separatorDouble(),
            footer
        });
    });

    screen.Loop(renderer);
    return 0;
}