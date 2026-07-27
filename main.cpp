#include <thread>

#include "maze.cpp"

#include "ftxui/screen/terminal.hpp"
#include "ftxui/component/component.hpp"
#include "ftxui/component/screen_interactive.hpp"
#include "ftxui/dom/elements.hpp"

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
    auto screen = ScreenInteractive::Fullscreen();
    AppState state;

    // strings for selectors
    const std::vector<std::string> gen_algorithms = {
        "DFS",
        "Kruskal's Algorithm",
        "Prim's Algorithm",
        "Wilson's Algorithm",
        "Recursive Division"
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