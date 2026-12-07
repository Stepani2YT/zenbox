#include <iostream>
#include <fstream>
#include <vector>
#include <string>
#include <filesystem>
#include <chrono>
#include <thread>
#include <random>
#include <ctime>
#include <csignal>
#include <atomic>
#include <algorithm>
#include <sstream>
#include <iomanip>
#include <cstdlib>

#ifdef _WIN32
    #define NOMINMAX
    #include <windows.h>
    #include <conio.h>
    #include <mmsystem.h>
    #pragma comment(lib, "winmm.lib")
#else
    #include <sys/ioctl.h>
    #include <unistd.h>
    #include <termios.h>
#endif

namespace fs = std::filesystem;

const std::string CUP_COLOR   = "\033[33m";
const std::string STEAM_COLOR = "\033[90m";
const std::string SNOW_CYAN   = "\033[96m";
const std::string SNOW_WHITE  = "\033[97m";
const std::string TREE_GREEN  = "\033[32m";
const std::string RESET       = "\033[0m";

std::atomic<bool> g_running{true};

void signal_handler(int) {
    g_running = false;
}

std::mt19937& get_rng() {
    static std::random_device rd;
    static std::mt19937 gen(rd());
    return gen;
}

int rand_int(int min_v, int max_v) {
    std::uniform_int_distribution<int> dist(min_v, max_v);
    return dist(get_rng());
}

double rand_double() {
    std::uniform_real_distribution<double> dist(0.0, 1.0);
    return dist(get_rng());
}

std::vector<std::string> split_utf8(const std::string& str) {
    std::vector<std::string> chars;
    for (size_t i = 0; i < str.size();) {
        unsigned char c = static_cast<unsigned char>(str[i]);
        size_t len = 1;
        if ((c & 0x80) == 0) len = 1;
        else if ((c & 0xE0) == 0xC0) len = 2;
        else if ((c & 0xF0) == 0xE0) len = 3;
        else if ((c & 0xF8) == 0xF0) len = 4;
        if (i + len > str.size()) len = 1;
        chars.push_back(str.substr(i, len));
        i += len;
    }
    return chars;
}

size_t utf8_len(const std::string& str) {
    return split_utf8(str).size();
}

std::string utf8_substr(const std::string& str, size_t start, size_t count) {
    auto chars = split_utf8(str);
    std::string res;
    for (size_t i = start; i < std::min(chars.size(), start + count); ++i) {
        res += chars[i];
    }
    return res;
}

std::string utf8_ljust(const std::string& str, size_t width) {
    size_t len = utf8_len(str);
    if (len >= width) return str;
    return str + std::string(width - len, ' ');
}

std::vector<std::string> split_lines(const std::string& s) {
    std::vector<std::string> lines;
    std::stringstream ss(s);
    std::string line;
    while (std::getline(ss, line)) {
        lines.push_back(line);
    }
    return lines;
}

const std::vector<std::string> steam_frames = {
    "    (  )   (   )  )\n     ) (   )  (  (\n     ( )  (    ) )",
    "     ) (   )  (  (\n    (  )   (   )  )\n     ) (   )  (  (",
    "     ( )  (    ) )\n     ) (   )  (  (\n    (  )   (   )  )",
    "    (  )   (   )  )\n     ( )  (    ) )\n     ) (   )  (  ("
};

const std::string cup_body =
    "     _____________\n    <_____________> ___\n\n"
    "    |             |/ _ \\\n    |               | | |\n"
    "    |               |_| |\n ___|             |\\___/\n"
    "/    \\___________/    \\\n\\_____________________/";

const std::vector<std::vector<std::string>> pine_trees = {
    {
        "    *    ",
        "   /.\\   ",
        "  /*~*\\  ",
        " /*. ~.\\ ",
        "/*~*.*~*\\",
        "   | |   "
    },
    {
        "   *   ",
        "  /.\\  ",
        " /*~*\\ ",
        "/*.*~*\\",
        "  | |  "
    }
};

void init_console() {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
    HANDLE hOut = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD dwMode = 0;
    if (GetConsoleMode(hOut, &dwMode)) {
        SetConsoleMode(hOut, dwMode | ENABLE_VIRTUAL_TERMINAL_PROCESSING);
    }
#endif
}

void clear_screen() {
#ifdef _WIN32
    std::system("cls");
#else
    std::system("clear");
#endif
}

std::pair<int, int> get_terminal_size() {
#ifdef _WIN32
    CONSOLE_SCREEN_BUFFER_INFO csbi;
    if (GetConsoleScreenBufferInfo(GetStdHandle(STD_OUTPUT_HANDLE), &csbi)) {
        int cols = csbi.srWindow.Right - csbi.srWindow.Left + 1;
        int rows = csbi.srWindow.Bottom - csbi.srWindow.Top + 1;
        return {cols, rows};
    }
    return {80, 24};
#else
    struct winsize w;
    if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &w) == 0 && w.ws_col > 0 && w.ws_row > 0) {
        return {w.ws_col, w.ws_row};
    }
    return {80, 24};
#endif
}

std::string select_menu(const std::string& prompt, const std::vector<std::string>& choices) {
    if (choices.empty()) return "";
    size_t selected = 0;
    std::cout << "\033[?25l";

    auto render_menu = [&](bool first_draw) {
        if (!first_draw) {
            std::cout << "\033[" << choices.size() << "A";
        }
        for (size_t i = 0; i < choices.size(); ++i) {
            std::cout << "\r\033[2K";
            if (i == selected) {
                std::cout << "\033[36m> " << choices[i] << "\033[0m\n";
            } else {
                std::cout << "  " << choices[i] << "\n";
            }
        }
        std::cout.flush();
    };

    std::cout << prompt << "\n";
    render_menu(true);

#ifdef _WIN32
    while (true) {
        int ch = _getch();
        if (ch == 224 || ch == 0) {
            ch = _getch();
            if (ch == 72) {
                selected = (selected == 0) ? choices.size() - 1 : selected - 1;
                render_menu(false);
            } else if (ch == 80) {
                selected = (selected + 1) % choices.size();
                render_menu(false);
            }
        } else if (ch == 13) {
            break;
        } else if (ch == 3) {
            std::cout << "\033[?25h";
            std::exit(0);
        }
    }
#else
    struct termios oldt, newt;
    tcgetattr(STDIN_FILENO, &oldt);
    newt = oldt;
    newt.c_lflag &= ~(ICANON | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &newt);

    while (true) {
        char c;
        if (read(STDIN_FILENO, &c, 1) <= 0) break;
        if (c == '\033') {
            char seq[2];
            if (read(STDIN_FILENO, &seq[0], 1) > 0 && read(STDIN_FILENO, &seq[1], 1) > 0) {
                if (seq[0] == '[') {
                    if (seq[1] == 'A') {
                        selected = (selected == 0) ? choices.size() - 1 : selected - 1;
                        render_menu(false);
                    } else if (seq[1] == 'B') {
                        selected = (selected + 1) % choices.size();
                        render_menu(false);
                    }
                }
            }
        } else if (c == '\n' || c == '\r') {
            break;
        }
    }
    tcsetattr(STDIN_FILENO, TCSANOW, &oldt);
#endif

    std::cout << "\033[?25h";
    return choices[selected];
}

#ifdef _WIN32
std::string read_utf8_line() {
    HANDLE hIn = GetStdHandle(STD_INPUT_HANDLE);
    DWORD mode = 0;
    if (GetConsoleMode(hIn, &mode)) {
        wchar_t wbuf[256];
        DWORD read_chars = 0;
        if (ReadConsoleW(hIn, wbuf, 255, &read_chars, nullptr) && read_chars > 0) {
            std::wstring wstr(wbuf, read_chars);
            while (!wstr.empty() && (wstr.back() == L'\r' || wstr.back() == L'\n')) {
                wstr.pop_back();
            }
            int size_needed = WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), static_cast<int>(wstr.size()), nullptr, 0, nullptr, nullptr);
            std::string res(size_needed, 0);
            WideCharToMultiByte(CP_UTF8, 0, wstr.c_str(), static_cast<int>(wstr.size()), &res[0], size_needed, nullptr, nullptr);
            return res;
        }
    }
    std::string fallback;
    std::getline(std::cin, fallback);
    return fallback;
}
#endif

std::string name_test() {
    if (!fs::exists("name")) {
        std::ofstream f("name", std::ios::binary);
        std::cout << "Если не хотите указывать имя — напишите: privacy\n";
        std::cout << "Ваше имя: " << std::flush;
#ifdef _WIN32
        std::string name = read_utf8_line();
#else
        std::string name;
        std::getline(std::cin, name);
#endif
        f << name;
        return name;
    }
    std::ifstream f("name", std::ios::binary);
    std::string content((std::istreambuf_iterator<char>(f)), std::istreambuf_iterator<char>());
    return content;
}

std::tm get_local_time() {
    std::time_t t = std::time(nullptr);
    std::tm tm_now{};
#ifdef _WIN32
    localtime_s(&tm_now, &t);
#else
    localtime_r(&t, &tm_now);
#endif
    return tm_now;
}

bool is_winter() {
    int month = get_local_time().tm_mon + 1;
    return (month == 12 || month == 1 || month == 2);
}

std::string get_welcome_text(const std::string& user_name, bool winter) {
    int h = get_local_time().tm_hour;
    if (winter) {
        if (5 <= h && h < 12) return "Морозное доброе утро, " + user_name + "! Время согреться.";
        if (12 <= h && h < 17) return "Уютной зимней работы, " + user_name;
        if (17 <= h && h < 23) return "Добрый зимний вечер, " + user_name + ", согреемся горячим чаем?";
        return "За окном зима. Выпей горячего чая и иди под тёплое одеяло";
    }
    if (5 <= h && h < 12) return "Доброе утро, " + user_name;
    if (12 <= h && h < 17) return "Приятной работы, " + user_name;
    if (17 <= h && h < 23) return "Добрый вечер, " + user_name + ", может чаю?";
    return "Выпей чая и иди спать";
}

void play_audio_loop(const fs::path& file_path) {
#ifdef _WIN32
    std::wstring wpath = file_path.wstring();
    std::wstring open_cmd = L"open \"" + wpath + L"\" type mpegvideo alias bg_audio";
    mciSendStringW(open_cmd.c_str(), nullptr, 0, nullptr);
    mciSendStringW(L"play bg_audio repeat", nullptr, 0, nullptr);
    while (g_running) {
        std::this_thread::sleep_for(std::chrono::milliseconds(200));
    }
    mciSendStringW(L"stop bg_audio", nullptr, 0, nullptr);
    mciSendStringW(L"close bg_audio", nullptr, 0, nullptr);
#else
    std::string escaped = file_path.string();
    while (g_running) {
        std::string cmd = "ffplay -nodisp -autoexit -loglevel quiet \"" + escaped + "\" >/dev/null 2>&1 || "
                          "mpg123 -q \"" + escaped + "\" >/dev/null 2>&1 || "
                          "afplay \"" + escaped + "\" >/dev/null 2>&1";
        int res = std::system(cmd.c_str());
        if (res != 0 && g_running) {
            std::this_thread::sleep_for(std::chrono::seconds(1));
        }
    }
#endif
}

void resize_snow(std::vector<std::vector<char>>& grid, std::vector<int>& drifts, int new_w, int new_h) {
    int choices[3] = {1, 1, 2};
    std::vector<int> new_drifts(new_w);
    for (int i = 0; i < new_w; ++i) {
        if (i < static_cast<int>(drifts.size())) {
            new_drifts[i] = drifts[i];
        } else {
            new_drifts[i] = choices[rand_int(0, 2)];
        }
    }

    std::vector<std::vector<char>> new_grid(new_h, std::vector<char>(new_w, ' '));
    int old_h = static_cast<int>(grid.size());
    int old_w = old_h > 0 ? static_cast<int>(grid[0].size()) : 0;

    for (int y = 0; y < std::min(old_h, new_h); ++y) {
        for (int x = 0; x < std::min(old_w, new_w); ++x) {
            if (y < new_h - new_drifts[x]) {
                new_grid[y][x] = grid[y][x];
            }
        }
    }
    grid = std::move(new_grid);
    drifts = std::move(new_drifts);
}

std::vector<std::pair<int, int>> get_tree_positions(int w, int cup_x, int art_w) {
    std::vector<std::pair<int, int>> positions;
    int x = 2;
    int idx = 0;
    while (x + 10 < cup_x - 3) {
        positions.emplace_back(x, idx % static_cast<int>(pine_trees.size()));
        x += 13;
        idx++;
    }
    x = cup_x + art_w + 4;
    while (x + 9 < w - 1) {
        positions.emplace_back(x, idx % static_cast<int>(pine_trees.size()));
        x += 13;
        idx++;
    }
    return positions;
}

struct Cell {
    std::string ch = " ";
    std::string color = "";
};

std::string render_scene(
    const std::string& steam,
    bool winter,
    std::vector<std::vector<char>>& grid,
    std::vector<int>& drifts,
    bool upd,
    const std::vector<std::string>& lines,
    int w,
    int h
) {
    auto art = split_lines(steam + "\n" + cup_body);
    int art_h = static_cast<int>(art.size());
    int art_w = 0;
    for (const auto& l : art) {
        art_w = std::max(art_w, static_cast<int>(l.size()));
    }

    int start_y = std::max(0, (h - (art_h + static_cast<int>(lines.size()) + 2) - 3) / 2);
    int cup_x = std::max(0, (w - art_w) / 2);

    if (winter && upd && h > 4 && w > 4) {
        std::vector<std::vector<char>> nxt(h, std::vector<char>(w, ' '));
        int dx_choices[4] = {-1, 0, 0, 1};
        char flakes[3] = {'*', '.', '+'};

        for (int y = 0; y < h; ++y) {
            for (int x = 0; x < w; ++x) {
                if (grid[y][x] != ' ') {
                    int nx = std::max(0, std::min(w - 1, x + dx_choices[rand_int(0, 3)]));
                    int ny = y + 1;
                    if (ny >= h - drifts[nx]) {
                        if (drifts[nx] < 4 && rand_double() < 0.35) {
                            int tx = std::max(0, std::min(w - 1, nx + rand_int(-1, 1)));
                            if (drifts[tx] < 4) drifts[tx]++;
                        }
                    } else if (ny < h) {
                        nxt[ny][nx] = grid[y][x];
                    }
                }
            }
        }
        for (int x = 0; x < w; ++x) {
            nxt[0][x] = (rand_double() < 0.03) ? flakes[rand_int(0, 2)] : ' ';
        }
        grid = std::move(nxt);
    }

    auto tree_spots = winter ? get_tree_positions(w, cup_x, art_w) : std::vector<std::pair<int, int>>{};
    std::ostringstream out;
    out << "\033[H";

    for (int y = 0; y < h; ++y) {
        std::vector<Cell> cells(w);

        if (winter) {
            for (const auto& [tx, t_idx] : tree_spots) {
                const auto& tree = pine_trees[t_idx];
                int base_y = h - 2;
                int top_y = base_y - static_cast<int>(tree.size()) + 1;
                if (top_y <= y && y <= base_y) {
                    const std::string& t_line = tree[y - top_y];
                    for (int dx = 0; dx < static_cast<int>(t_line.size()); ++dx) {
                        char ch = t_line[dx];
                        if (ch != ' ' && 0 <= tx + dx && tx + dx < w) {
                            std::string t_col;
                            if (ch == '*' || ch == '.' || ch == '~') t_col = SNOW_WHITE;
                            else if (ch == '|') t_col = CUP_COLOR;
                            else t_col = TREE_GREEN;
                            cells[tx + dx] = {std::string(1, ch), t_col};
                        }
                    }
                }
            }
        }

        if (winter) {
            for (int x = 0; x < w; ++x) {
                char ch = grid[y][x];
                if (ch != ' ') {
                    cells[x] = {std::string(1, ch), (ch == '.') ? SNOW_WHITE : SNOW_CYAN};
                }
            }
        }

        if (winter) {
            for (int x = 0; x < w; ++x) {
                if (drifts[x] > 0 && y >= h - drifts[x]) {
                    if (y == h - drifts[x]) {
                        cells[x] = {((x + y) % 2 == 0) ? "~" : ".", SNOW_WHITE};
                    } else {
                        cells[x] = {((x * 3 + y) % 4 == 0) ? "*" : "o", ((x + y) % 3 == 0) ? SNOW_CYAN : SNOW_WHITE};
                    }
                }
            }
        }

        if (start_y <= y && y < start_y + art_h) {
            int ay = y - start_y;
            const std::string& line = art[ay];
            const std::string& col = (ay < 3) ? STEAM_COLOR : CUP_COLOR;

            size_t first_non_space = line.find_first_not_of(' ');
            size_t last_non_space = line.find_last_not_of(' ');
            int lb = (first_non_space == std::string::npos) ? static_cast<int>(line.size()) : static_cast<int>(first_non_space);
            int rb = (last_non_space == std::string::npos) ? 0 : static_cast<int>(last_non_space + 1);

            if (ay < 3) {
                for (int px = std::max(0, cup_x + lb - 2); px < std::min(w, cup_x + rb + 2); ++px) {
                    cells[px] = {" ", ""};
                }
            }
            for (int x = 0; x < static_cast<int>(line.size()); ++x) {
                char ch = line[x];
                if ((ch != ' ' || (ay >= 3 && lb <= x && x < rb)) && 0 <= cup_x + x && cup_x + x < w) {
                    cells[cup_x + x] = {std::string(1, ch), col};
                }
            }
        }

        int ty = start_y + art_h + 2;
        if (ty <= y && y < ty + static_cast<int>(lines.size())) {
            std::string txt = utf8_substr(lines[y - ty], 0, w);
            auto txt_chars = split_utf8(txt);
            int txt_len = static_cast<int>(txt_chars.size());
            int tx = std::max(0, (w - txt_len) / 2);

            for (int px = std::max(0, tx - 2); px < std::min(w, tx + txt_len + 2); ++px) {
                cells[px] = {" ", ""};
            }
            for (int i = 0; i < txt_len; ++i) {
                if (0 <= tx + i && tx + i < w) {
                    cells[tx + i] = {txt_chars[i], ""};
                }
            }
        }

        for (int x = 0; x < w; ++x) {
            if (!cells[x].color.empty()) {
                out << cells[x].color << cells[x].ch << RESET;
            } else {
                out << cells[x].ch;
            }
        }
        if (y + 1 < h) out << "\n";
    }

    return out.str();
}

std::string trim(const std::string& s) {
    size_t start = s.find_first_not_of(" \t\r\n");
    if (start == std::string::npos) return "";
    size_t end = s.find_last_not_of(" \t\r\n");
    return s.substr(start, end - start + 1);
}

std::string path_stem_utf8(const fs::path& p) {
    auto u8 = p.stem().u8string();
    return std::string(reinterpret_cast<const char*>(u8.data()), u8.size());
}

int main() {
    init_console();
    std::signal(SIGINT, signal_handler);

    std::string user_name = name_test();
    bool session_started = false;
    std::chrono::steady_clock::time_point start_time;

    fs::path folder("./sounds");
    std::vector<std::string> files;

    if (fs::exists(folder) && fs::is_directory(folder)) {
        for (const auto& entry : fs::directory_iterator(folder)) {
            if (entry.is_regular_file() && entry.path().extension() == ".mp3") {
                files.push_back(path_stem_utf8(entry.path()));
            }
        }
    }

    if (files.empty()) {
        std::cout << "В папке sounds нет mp3 файлов.\n";
    } else {
        std::string choice = select_menu("Выберите звуки:", files);
        if (!choice.empty()) {
            clear_screen();
            std::cout << "\033[?25l" << std::flush;

            fs::path audio_file = folder / fs::u8path(choice + ".mp3");
            std::thread audio_thread(play_audio_loop, audio_file);
            audio_thread.detach();

            bool winter = is_winter();
            std::string msg = get_welcome_text(user_name, winter);
            size_t msg_len = utf8_len(msg);

            auto [cols, rows] = get_terminal_size();
            int w = std::max(20, cols - 1);
            int h = std::max(15, rows - 1);

            std::vector<std::vector<char>> grid(h, std::vector<char>(w, ' '));
            int drift_choices[3] = {1, 1, 2};
            std::vector<int> drifts(w);
            for (int i = 0; i < w; ++i) drifts[i] = drift_choices[rand_int(0, 2)];

            size_t chars = 0;
            size_t idx = 0;
            int tick = 0;
            start_time = std::chrono::steady_clock::now();
            session_started = true;

            while (g_running) {
                auto [ccols, crows] = get_terminal_size();
                int nw = ccols - 1;
                int nh = crows - 1;
                if (nw >= 20 && nh >= 15 && (nw != w || nh != h)) {
                    resize_snow(grid, drifts, nw, nh);
                    w = nw;
                    h = nh;
                    clear_screen();
                }

                if (chars < msg_len) chars++;

                auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
                    std::chrono::steady_clock::now() - start_time
                ).count();

                int hrs = static_cast<int>(elapsed / 3600);
                int rem = static_cast<int>(elapsed % 3600);
                int mins = rem / 60;
                int secs = rem % 60;

                std::ostringstream t_ss;
                if (hrs > 0) {
                    t_ss << std::setfill('0') << std::setw(2) << hrs << ":"
                         << std::setw(2) << mins << ":" << std::setw(2) << secs;
                } else {
                    t_ss << std::setfill('0') << std::setw(2) << mins << ":"
                         << std::setw(2) << secs;
                }

                std::vector<std::string> lines = {
                    utf8_ljust(utf8_substr(msg, 0, chars), msg_len),
                    "",
                    "Играет: " + choice,
                    "Время сессии: " + t_ss.str(),
                    "",
                    "Нажми Ctrl+C для выхода..."
                };

                std::cout << render_scene(steam_frames[idx], winter, grid, drifts, tick % 4 == 0, lines, w, h) << std::flush;

                tick++;
                if (tick % 6 == 0) idx = (idx + 1) % steam_frames.size();
                std::this_thread::sleep_for(std::chrono::milliseconds(50));
            }
        }
    }

    std::cout << "\033[?25h" << std::flush;
    if (session_started) {
        auto total_mins = std::chrono::duration_cast<std::chrono::minutes>(
            std::chrono::steady_clock::now() - start_time
        ).count();
        std::cout << "\nИтог сессии: " << total_mins << " мин.\n";
    }
    if (trim(user_name) != "privacy") {
        std::cout << "Пока, " << user_name << "\n";
    }

    return 0;
}
