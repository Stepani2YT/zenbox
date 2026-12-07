from pathlib import Path
import questionary
from playsound3 import playsound
import os, time, random, shutil, threading
from datetime import datetime

CUP_COLOR, STEAM_COLOR = "\033[33m", "\033[90m"
SNOW_CYAN, SNOW_WHITE, TREE_GREEN, RESET = "\033[96m", "\033[97m", "\033[32m", "\033[0m"

steam_frames = [
    "    (  )   (   )  )\n     ) (   )  (  (\n     ( )  (    ) )",
    "     ) (   )  (  (\n    (  )   (   )  )\n     ) (   )  (  (",
    "     ( )  (    ) )\n     ) (   )  (  (\n    (  )   (   )  )",
    "    (  )   (   )  )\n     ( )  (    ) )\n     ) (   )  (  ("
]

cup_body = (
    "     _____________\n    <_____________> ___\n\n"
    "    |             |/ _ \\\n    |               | | |\n"
    "    |               |_| |\n ___|             |\\___/\n"
    "/    \\___________/    \\\n\\_____________________/"
)

pine_trees = [
    [
        "    *    ",
        "   /.\\   ",
        "  /*~*\\  ",
        " /*. ~.\\ ",
        "/*~*.*~*\\",
        "   | |   "
    ],
    [
        "   *   ",
        "  /.\\  ",
        " /*~*\\ ",
        "/*.*~*\\",
        "  | |  "
    ]
]

def name_test():
    if not os.path.exists('name'):
        with open('name', 'w', encoding='utf-8') as f:
            print("Если не хотите указывать имя — напишите: privacy")
            name = input('Ваше имя: ')
            f.write(name)
            return name
    with open('name', 'r', encoding='utf-8') as f:
        return f.read()

def is_winter():
    return datetime.now().month in (12, 1, 2)

def get_welcome_text(user_name, winter):
    h = datetime.now().hour
    if winter:
        if 5 <= h < 12: return f"Морозное доброе утро, {user_name}! Время согреться."
        if 12 <= h < 17: return f"Уютной зимней работы, {user_name}"
        if 17 <= h < 23: return f"Добрый зимний вечер, {user_name}, согреемся горячим чаем?"
        return "За окном зима. Выпей горячего чая и иди под тёплое одеяло"
    if 5 <= h < 12: return f"Доброе утро, {user_name}"
    if 12 <= h < 17: return f"Приятной работы, {user_name}"
    if 17 <= h < 23: return f"Добрый вечер, {user_name}, может чаю?"
    return "Выпей чая и иди спать"

def play_audio_loop(file_path):
    while True:
        playsound(str(file_path))

def resize_snow(old_grid, old_drifts, new_w, new_h):
    drifts = (old_drifts + [random.choice([1, 1, 2]) for _ in range(max(0, new_w - len(old_drifts)))])[:new_w]
    grid = [[' ' for _ in range(new_w)] for _ in range(new_h)]
    for y in range(min(len(old_grid), new_h)):
        for x in range(min(len(old_grid[0]) if old_grid else 0, new_w)):
            if y < new_h - drifts[x]:
                grid[y][x] = old_grid[y][x]
    return grid, drifts

def get_tree_positions(w, cup_x, art_w):
    positions = []
    # Расставляем ёлки слева от кружки
    x = 2
    idx = 0
    while x + 10 < cup_x - 3:
        positions.append((x, idx % len(pine_trees)))
        x += 13
        idx += 1
    # Расставляем ёлки справа от кружки
    x = cup_x + art_w + 4
    while x + 9 < w - 1:
        positions.append((x, idx % len(pine_trees)))
        x += 13
        idx += 1
    return positions

def render_scene(steam, winter, grid, drifts, upd, lines, w, h):
    art = (steam + '\n' + cup_body).split('\n')
    art_h, art_w = len(art), max(len(l) for l in art)
    start_y = max(0, (h - (art_h + len(lines) + 2) - 3) // 2)
    cup_x = max(0, (w - art_w) // 2)

    if winter and upd and h > 4 and w > 4:
        nxt = [[' ' for _ in range(w)] for _ in range(h)]
        for y in range(h):
            for x in range(w):
                if grid[y][x] != ' ':
                    nx = max(0, min(w - 1, x + random.choice([-1, 0, 0, 1])))
                    ny = y + 1
                    if ny >= h - drifts[nx]:
                        if drifts[nx] < 4 and random.random() < 0.35:
                            tx = max(0, min(w - 1, nx + random.choice([-1, 0, 1])))
                            if drifts[tx] < 4: drifts[tx] += 1
                    elif ny < h:
                        nxt[ny][nx] = grid[y][x]
        nxt[0] = [random.choice(['*', '.', '+']) if random.random() < 0.03 else ' ' for _ in range(w)]
        grid[:] = nxt

    tree_spots = get_tree_positions(w, cup_x, art_w) if winter else []
    screen_lines = []

    for y in range(h):
        cells = [(' ', '')] * w

        # 1. Рисуем заснеженные ёлки на заднем плане (стоят на уровне сугробов)
        if winter:
            for tx, t_idx in tree_spots:
                tree = pine_trees[t_idx]
                base_y = h - 2
                top_y = base_y - len(tree) + 1
                if top_y <= y <= base_y:
                    t_line = tree[y - top_y]
                    for dx, ch in enumerate(t_line):
                        if ch != ' ' and 0 <= tx + dx < w:
                            if ch in ('*', '.', '~'):
                                t_col = SNOW_WHITE
                            elif ch == '|':
                                t_col = CUP_COLOR
                            else:
                                t_col = TREE_GREEN
                            cells[tx + dx] = (ch, t_col)

        # 2. Накладываем падающий снег поверх ёлок
        if winter:
            for x in range(w):
                ch = grid[y][x]
                if ch != ' ':
                    cells[x] = (ch, SNOW_WHITE if ch == '.' else SNOW_CYAN)

        # 3. Рисуем сугробы в самом низу
        if winter:
            for x in range(w):
                if drifts[x] > 0 and y >= h - drifts[x]:
                    cells[x] = (('~' if (x + y) % 2 == 0 else '.'), SNOW_WHITE) if y == h - drifts[x] else (('*' if (x * 3 + y) % 4 == 0 else 'o'), SNOW_CYAN if (x + y) % 3 == 0 else SNOW_WHITE)

        # 4. Накладываем пар и кружку с защитной зоной
        if start_y <= y < start_y + art_h:
            ay = y - start_y
            line, col = art[ay], (STEAM_COLOR if ay < 3 else CUP_COLOR)
            lb, rb = len(line) - len(line.lstrip(' ')), len(line.rstrip(' '))
            if ay < 3:
                for px in range(max(0, cup_x + lb - 2), min(w, cup_x + rb + 2)):
                    cells[px] = (' ', '')
            for x, ch in enumerate(line):
                if (ch != ' ' or (ay >= 3 and lb <= x < rb)) and 0 <= cup_x + x < w:
                    cells[cup_x + x] = (ch, col)

        # 5. Накладываем черно-белый текст по центру
        ty = start_y + art_h + 2
        if ty <= y < ty + len(lines):
            txt = lines[y - ty][:w]
            tx = max(0, (w - len(txt)) // 2)
            for px in range(max(0, tx - 2), min(w, tx + len(txt) + 2)): cells[px] = (' ', '')
            for i, ch in enumerate(txt):
                if 0 <= tx + i < w: cells[tx + i] = (ch, '')

        screen_lines.append("".join(f"{c}{ch}{RESET}" if c else ch for ch, c in cells))
    return "\033[H" + "\n".join(screen_lines)

user_name, start_time = name_test(), None
try:
    folder = Path("./sounds")
    files = [f.stem for f in folder.iterdir() if f.is_file() and f.suffix == '.mp3']
    if not files:
        print("В папке sounds нет mp3 файлов.")
    else:
        choice = questionary.select("Выберите звуки:", choices=files).ask()
        if choice:
            os.system('cls' if os.name == 'nt' else 'clear')
            print("\033[?25l", end="")
            threading.Thread(target=play_audio_loop, args=(folder / f"{choice}.mp3",), daemon=True).start()

            winter = is_winter()
            msg = get_welcome_text(user_name, winter)
            sz = shutil.get_terminal_size((80, 24))
            w, h = max(20, sz.columns - 1), max(15, sz.lines - 1)
            grid = [[' ' for _ in range(w)] for _ in range(h)]
            drifts = [random.choice([1, 1, 2]) for _ in range(w)]
            chars = idx = tick = 0
            start_time = time.time()

            while True:
                csz = shutil.get_terminal_size((80, 24))
                nw, nh = csz.columns - 1, csz.lines - 1
                if nw >= 20 and nh >= 15 and (nw != w or nh != h):
                    grid, drifts = resize_snow(grid, drifts, nw, nh)
                    w, h = nw, nh
                    os.system('cls' if os.name == 'nt' else 'clear')

                if chars < len(msg): chars += 1
                hrs, rem = divmod(int(time.time() - start_time), 3600)
                mins, secs = divmod(rem, 60)
                t_str = f"{hrs:02d}:{mins:02d}:{secs:02d}" if hrs else f"{mins:02d}:{secs:02d}"

                lines = [msg[:chars].ljust(len(msg)), "", f"Играет: {choice}", f"Время сессии: {t_str}", "", "Нажми Ctrl+C для выхода..."]
                print(render_scene(steam_frames[idx], winter, grid, drifts, tick % 4 == 0, lines, w, h), end="", flush=True)

                tick += 1
                if tick % 6 == 0: idx = (idx + 1) % len(steam_frames)
                time.sleep(0.05)
except KeyboardInterrupt:
    pass
finally:
    print("\033[?25h", end="")
    if start_time: print(f"\nИтог сессии: {int((time.time() - start_time) // 60)} мин.")
    if user_name.strip() != 'privacy': print(f"Пока, {user_name}")
