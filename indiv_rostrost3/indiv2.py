"""
Корнуэльская комната: обратная трассировка лучей (лекция 13).

Сцена
  * комната - большой куб [-2, 2]^3, все 6 граней на месте (камера стоит внутри, у передней стены);
  * 2 шара и 2 куба (включаются галочками), один или два точечных источника света;
  * зеркальность и прозрачность включаются отдельно для шаров и для кубов;
  * любую стену комнаты можно сделать зеркальной.

Алгоритм (слайды 27-37 лекции):
  для каждого пикселя пускаем первичный луч; в точке пересечения строим
    - теневые лучи к источникам света (прозрачный предмет ослабляет свет, непрозрачный закрывает),
    - луч отражения   R = I - 2N(N.I),
    - луч преломления T = (n1/n2) I - [cos(t) + (n1/n2)(N.I)] N,
  цвет узла:  I = I_local + k_refl * I_refl + k_refr * I_refr,
  глубина рекурсии ограничена (слайды 40-43). Local = ambient + diffuse (Ламберт) + specular (Фонг).
Лучи считаются сразу пачками (numpy), поэтому картинка строится за секунды, а не за минуты.

Запуск: python cornell_box.py       (нужны numpy и tkinter)
"""
import math
import time

import numpy as np

# ============================= ПАРАМЕТРЫ СЦЕНЫ =============================

LO, HI = -2.0, 2.0                 # комната - куб [LO, HI]^3
EPS = 1e-3                         # сдвиг начала вторичных лучей, чтобы не пересечь свою же поверхность
INF = 1e30
MAX_DEPTH = 5                      # глубина рекурсии (число переотражений)
AMBIENT = 0.12                     # фоновая составляющая
ATTENUATION = 0.08                 # ослабление света с расстоянием: 1 / (1 + ATTENUATION * d^2)
SHININESS = 60                     # блеск для specular (модель Фонга)
K_SPECULAR = 0.5
GLASS_IOR = 1.5                    # коэффициент преломления стекла
SHADOW_THROUGH_GLASS = 0.5         # какая доля света проходит через прозрачный предмет (слайд 30)

CAMERA_POS = np.array([0.0, -0.6, 1.95])    # камера внутри комнаты, у передней стены, смотрит вдоль -Z
CAMERA_FOV = 75.0                           # угол обзора по вертикали, градусы
CAMERA_PITCH = -1.0                         # небольшой наклон камеры вниз, градусы

# Стены: номер = 2 * ось + (0 для нижней плоскости, 1 для верхней)
WALL_NORMAL = np.array([[1, 0, 0], [-1, 0, 0], [0, 1, 0], [0, -1, 0], [0, 0, 1], [0, 0, -1]], float)  # внутрь комнаты
WALL_COLOR = np.array([[0.75, 0.15, 0.15], [0.15, 0.60, 0.15], [0.78, 0.78, 0.78],
                       [0.78, 0.78, 0.78], [0.78, 0.78, 0.78], [0.78, 0.78, 0.78]])
WALLS = {"нет": None, "левая (красная)": 0, "правая (зелёная)": 1, "пол": 2,
         "потолок": 3, "задняя": 4, "передняя (за камерой)": 5}


def make_box_rotation(angle_deg):
    """Матрица поворота вокруг оси Y (локальные координаты куба -> мировые)."""
    c, s = math.cos(math.radians(angle_deg)), math.sin(math.radians(angle_deg))
    return np.array([[c, 0, s], [0, 1, 0], [-s, 0, c]])


# size: у шара - радиус, у куба - половина стороны
OBJECTS = [
    {"name": "Шар 1", "kind": "sphere", "center": np.array([-1.20, -1.45, -1.30]), "size": 0.55,
     "R": None, "color": np.array([0.25, 0.45, 0.95])},
    {"name": "Шар 2", "kind": "sphere", "center": np.array([0.30, -1.55, -0.45]), "size": 0.45,
     "R": None, "color": np.array([0.95, 0.80, 0.20])},
    {"name": "Куб 1", "kind": "cube", "center": np.array([1.10, -1.55, -1.30]), "size": 0.45,
     "R": make_box_rotation(25), "color": np.array([0.90, 0.90, 0.90])},
    {"name": "Куб 2", "kind": "cube", "center": np.array([-0.85, -1.62, -0.45]), "size": 0.38,
     "R": make_box_rotation(-20), "color": np.array([0.95, 0.55, 0.15])},
]


# ============================ ВЕКТОРНЫЕ ПОМОЩНИКИ ============================

def normalize(v):
    return v / np.linalg.norm(v, axis=1, keepdims=True)


def reflect_dir(d, n):
    """Закон отражения: R = I - 2 N (N . I)."""
    return d - 2.0 * np.sum(d * n, axis=1, keepdims=True) * n


# =============================== ПЕРЕСЕЧЕНИЯ ===============================

def sphere_hit(o, d, center, r):
    """Расстояние t до ближайшего пересечения луча со сферой (INF - нет пересечения)."""
    oc = o - center
    b = np.sum(oc * d, axis=1)
    c = np.sum(oc * oc, axis=1) - r * r
    disc = b * b - c
    ok = disc > 0
    sq = np.sqrt(np.where(ok, disc, 0.0))
    t1, t2 = -b - sq, -b + sq
    t = np.where(t1 > EPS, t1, np.where(t2 > EPS, t2, INF))     # изнутри шара берём дальнюю точку
    return np.where(ok, t, INF)


def box_hit(o, d, center, half, R):
    """Куб (повёрнутый вокруг Y): переводим луч в систему координат куба и применяем метод слабов."""
    ol = (o - center) @ R
    dl = d @ R
    dl = np.where(np.abs(dl) < 1e-12, 1e-12, dl)
    t1, t2 = (-half - ol) / dl, (half - ol) / dl
    t_near = np.max(np.minimum(t1, t2), axis=1)
    t_far = np.min(np.maximum(t1, t2), axis=1)
    ok = t_far > np.maximum(t_near, EPS)
    t = np.where(t_near > EPS, t_near, t_far)                   # изнутри куба берём дальнюю грань
    return np.where(ok, t, INF)


def box_normal(p, center, half, R):
    pl = (p - center) @ R
    axis = np.argmax(np.abs(pl), axis=1)                        # какая грань ближе всего к точке
    idx = np.arange(len(p))
    n = np.zeros_like(pl)
    n[idx, axis] = np.sign(pl[idx, axis])
    return n @ R.T


def object_hit(ob, o, d):
    if ob["kind"] == "sphere":
        return sphere_hit(o, d, ob["center"], ob["size"])
    return box_hit(o, d, ob["center"], ob["size"], ob["R"])


def object_normal(ob, p):
    if ob["kind"] == "sphere":
        return (p - ob["center"]) / ob["size"]
    return box_normal(p, ob["center"], ob["size"], ob["R"])


def room_hit(o, d):
    """Пересечение лучей, летящих ВНУТРИ комнаты, с её шестью гранями. Возвращает t и номер стены."""
    d = np.where(np.abs(d) < 1e-12, 1e-12, d)
    t = np.where(d > 0, (HI - o) / d, (LO - o) / d)             # плоскость, к которой летит луч, по каждой оси
    axis = np.argmin(t, axis=1)
    idx = np.arange(len(o))
    return t[idx, axis], axis * 2 + (d[idx, axis] > 0)


# ============================== МАТЕРИАЛЫ ==============================

def material(ob, cfg):
    """k_refl и k_refr из формулы лекции (слайд 37); k_refl + k_refr <= 1, остальное - диффузная часть."""
    kind = ob["kind"]
    if cfg["glass"][kind]:
        return 0.10, 0.85          # стекло: немного отражает, в основном пропускает
    if cfg["mirror"][kind]:
        return 0.80, 0.0           # зеркало
    return 0.0, 0.0                # матовый непрозрачный предмет


def shadow_visibility(o, l, dist, cfg, objs):
    """Теневые лучи: 1 - свет доходит, 0 - тень. Прозрачный предмет ослабляет свет (слайд 30)."""
    vis = np.ones(len(o))
    for ob in objs:
        blocked = object_hit(ob, o, l) < dist
        if blocked.any():
            k_refl, k_refr = material(ob, cfg)
            vis = np.where(blocked, vis * (SHADOW_THROUGH_GLASS if k_refr > 0 else 0.0), vis)
    return vis


# ============================ ТРАССИРОВКА ЛУЧЕЙ ============================

def trace(o, d, depth, cfg, objs):
    """Цвет для пачки лучей (o - начала, d - единичные направления)."""
    n = len(o)
    if n == 0:
        return np.zeros((0, 3))

    # 1. ближайшее пересечение: стены комнаты или предмет
    t, wall = room_hit(o, d)
    hit = np.full(n, -1)
    for k, ob in enumerate(objs):
        tk = object_hit(ob, o, d)
        closer = tk < t
        t = np.where(closer, tk, t)
        hit = np.where(closer, k, hit)
    p = o + d * t[:, None]

    # 2. нормаль, цвет и свойства поверхности в точках попадания
    normal = np.zeros((n, 3))
    base = np.zeros((n, 3))
    k_refl = np.zeros(n)
    k_refr = np.zeros(n)
    is_wall = hit < 0
    normal[is_wall] = WALL_NORMAL[wall[is_wall]]
    base[is_wall] = WALL_COLOR[wall[is_wall]]
    if cfg["mirror_wall"] is not None:
        k_refl[is_wall & (wall == cfg["mirror_wall"])] = 0.85
    for k, ob in enumerate(objs):
        m = hit == k
        if m.any():
            normal[m] = object_normal(ob, p[m])
            base[m] = ob["color"]
            k_refl[m], k_refr[m] = material(ob, cfg)
    inside = np.sum(d * normal, axis=1) > 0                     # луч вышел изнутри стеклянного предмета
    normal = np.where(inside[:, None], -normal, normal)         # нормаль всегда смотрит навстречу лучу

    # 3. локальная освещённость: ambient + diffuse (Ламберт) + specular (Фонг), с тенями
    diffuse = base * cfg["ambient"]
    specular = np.zeros((n, 3))
    for light in cfg["lights"]:
        to_light = light["pos"] - p
        dist = np.linalg.norm(to_light, axis=1)
        l = to_light / dist[:, None]
        ndl = np.sum(normal * l, axis=1)
        vis = np.zeros(n)
        lit = np.where(ndl > 0)[0]                              # точка обращена к свету
        if len(lit):
            vis[lit] = shadow_visibility(p[lit] + normal[lit] * EPS, l[lit], dist[lit], cfg, objs)
        power = light["intensity"] / (1.0 + ATTENUATION * dist ** 2) * vis
        diffuse += base * light["color"] * (power * np.clip(ndl, 0, None))[:, None]
        r = reflect_dir(-l, normal)
        spec = np.clip(np.sum(r * -d, axis=1), 0, None) ** SHININESS * power * (ndl > 0)
        specular += light["color"] * spec[:, None]
    share = np.clip(1.0 - k_refl - k_refr, 0.0, 1.0)            # доля диффузной части
    color = diffuse * share[:, None] + specular * (K_SPECULAR * (hit >= 0))[:, None]

    # 4. вторичные лучи: отражение и преломление (если не исчерпана глубина)
    if depth < MAX_DEPTH:
        # преломление: T = eta*I + (eta*cos_i - cos_t)*N, eta = n1/n2
        refr = np.where(k_refr > 0)[0]
        refr_dir = np.zeros((n, 3))
        if len(refr):
            eta = np.where(inside[refr], GLASS_IOR, 1.0 / GLASS_IOR)
            cos_i = -np.sum(d[refr] * normal[refr], axis=1)
            k = 1.0 - eta ** 2 * (1.0 - cos_i ** 2)
            total = k < 0                                       # полное внутреннее отражение
            refr_dir[refr] = eta[:, None] * d[refr] + (eta * cos_i - np.sqrt(np.clip(k, 0, None)))[:, None] * normal[refr]
            k_refl[refr[total]] += k_refr[refr[total]]          # вся энергия уходит в отражение
            k_refr[refr[total]] = 0.0

        ridx = np.where(k_refl > 0)[0]
        if len(ridx):
            rd = reflect_dir(d[ridx], normal[ridx])
            color[ridx] += k_refl[ridx][:, None] * trace(p[ridx] + rd * EPS, rd, depth + 1, cfg, objs)

        tidx = np.where(k_refr > 0)[0]
        if len(tidx):
            td = normalize(refr_dir[tidx])
            tint = 0.5 + 0.5 * base[tidx]                        # лёгкая окраска стекла цветом предмета
            color[tidx] += k_refr[tidx][:, None] * tint * trace(p[tidx] + td * EPS, td, depth + 1, cfg, objs)
    return color


def render(width, height, cfg):
    """Строит изображение: массив height x width x 3 типа uint8."""
    objs = [ob for ob, on in zip(OBJECTS, cfg["on"]) if on]
    tan = math.tan(math.radians(CAMERA_FOV) / 2)
    xs = (2 * (np.arange(width) + 0.5) / width - 1) * tan * width / height
    ys = (1 - 2 * (np.arange(height) + 0.5) / height) * tan
    X, Y = np.meshgrid(xs, ys)
    d = normalize(np.stack([X, Y, -np.ones_like(X)], axis=-1).reshape(-1, 3))
    c, s = math.cos(math.radians(CAMERA_PITCH)), math.sin(math.radians(CAMERA_PITCH))
    d = normalize(np.stack([d[:, 0], d[:, 1] * c - d[:, 2] * s, d[:, 1] * s + d[:, 2] * c], axis=1))   # поворот вокруг X
    o = np.tile(CAMERA_POS, (width * height, 1))
    img = trace(o, d, 0, cfg, objs).reshape(height, width, 3)
    return (np.clip(img, 0, 1) ** (1 / 2.2) * 255).astype(np.uint8)       # гамма-коррекция


def render_aa(width, height, cfg):
    """Сглаживание: считаем в 2 раза больше и усредняем блоки 2x2."""
    if not cfg.get("aa"):
        return render(width, height, cfg)
    big = render(width * 2, height * 2, cfg).astype(np.float32)
    return big.reshape(height, 2, width, 2, 3).mean(axis=(1, 3)).astype(np.uint8)


# ================================== ОКНО ==================================

def main():
    import tkinter as tk
    from tkinter import filedialog, messagebox, ttk

    window = tk.Tk()
    window.title("Корнуэльская комната: трассировка лучей")
    left = ttk.Frame(window, padding=8)
    left.pack(side="left", fill="y")
    picture = tk.Label(window, bg="#202020")
    picture.pack(side="right", fill="both", expand=True)

    on_vars = [tk.BooleanVar(value=True) for _ in OBJECTS]
    mirror = {"sphere": tk.BooleanVar(value=False), "cube": tk.BooleanVar(value=False)}
    glass = {"sphere": tk.BooleanVar(value=False), "cube": tk.BooleanVar(value=False)}
    light2_on = tk.BooleanVar(value=False)
    aa_var = tk.BooleanVar(value=False)
    state = {"image": None, "job": None}
    sliders = {}

    def read_cfg():
        lights = [{"pos": np.array([sliders["l1x"].get(), sliders["l1y"].get(), sliders["l1z"].get()]),
                   "color": np.array([1.0, 1.0, 1.0]), "intensity": 1.15}]
        if light2_on.get():
            lights.append({"pos": np.array([sliders["l2x"].get(), sliders["l2y"].get(), sliders["l2z"].get()]),
                           "color": np.array([1.0, 0.85, 0.6]), "intensity": 0.6})
        return {"on": [v.get() for v in on_vars],
                "mirror": {k: v.get() for k, v in mirror.items()},
                "glass": {k: v.get() for k, v in glass.items()},
                "mirror_wall": WALLS[wall_box.get()], "lights": lights,
                "ambient": AMBIENT, "aa": aa_var.get()}

    def draw():
        state["job"] = None
        cfg = read_cfg()
        if not any(cfg["on"]):
            messagebox.showinfo("Сцена пуста", "Включите хотя бы один предмет.")
            return
        size = int(quality_box.get().split("(")[1].rstrip(")"))
        status.config(text="Считаю...")
        window.update_idletasks()
        start = time.time()
        img = render_aa(size, size, cfg)
        elapsed = time.time() - start
        data = b"P6 %d %d 255\n" % (size, size) + img.tobytes()      # PPM понимает tkinter.PhotoImage
        photo = tk.PhotoImage(data=data)
        zoom = max(1, 640 // size)
        state["image"] = photo.zoom(zoom, zoom) if zoom > 1 else photo
        picture.config(image=state["image"])
        status.config(text=f"Готово за {elapsed:.1f} с")

    def schedule(_=None):
        """Перерисовка с небольшой задержкой (при движении ползунка считаем только последнее положение)."""
        if state["job"]:
            window.after_cancel(state["job"])
        state["job"] = window.after(250, draw)

    def save():
        if state["image"] is None:
            return
        path = filedialog.asksaveasfilename(defaultextension=".png", filetypes=[("PNG", "*.png")])
        if path:
            state["image"].write(path, format="png")

    def check(parent, text, var):
        ttk.Checkbutton(parent, text=text, variable=var, command=schedule).pack(anchor="w")

    def slider(parent, key, text, low, high, value):
        s = tk.Scale(parent, label=text, from_=low, to=high, resolution=0.05, orient="horizontal",
                     command=schedule, length=240)
        s.set(value)
        s.pack(fill="x")
        sliders[key] = s

    tabs = ttk.Notebook(left)
    tabs.pack(fill="both", expand=True)
    tab_scene, tab_mat, tab_light = (ttk.Frame(tabs, padding=8) for _ in range(3))
    tabs.add(tab_scene, text="Сцена")
    tabs.add(tab_mat, text="Материалы")
    tabs.add(tab_light, text="Свет")

    # --- сцена ---
    ttk.Label(tab_scene, text="Предметы в комнате").pack(anchor="w")
    for ob, var in zip(OBJECTS, on_vars):
        check(tab_scene, ob["name"], var)
    ttk.Label(tab_scene, text="\nКачество (размер картинки)").pack(anchor="w")
    quality_box = ttk.Combobox(tab_scene, values=["Быстро (160)", "Нормально (240)", "Хорошо (320)", "Отлично (400)"],
                               state="readonly", width=18)
    quality_box.set("Нормально (240)")
    quality_box.pack(anchor="w", pady=2)
    quality_box.bind("<<ComboboxSelected>>", schedule)
    check(tab_scene, "Сглаживание краёв (в 4 раза медленнее)", aa_var)

    # --- материалы ---
    ttk.Label(tab_mat, text="Зеркальность").pack(anchor="w")
    check(tab_mat, "Шары зеркальные", mirror["sphere"])
    check(tab_mat, "Кубы зеркальные", mirror["cube"])
    ttk.Label(tab_mat, text="\nПрозрачность (стекло)").pack(anchor="w")
    check(tab_mat, "Шары прозрачные", glass["sphere"])
    check(tab_mat, "Кубы прозрачные", glass["cube"])
    ttk.Label(tab_mat, text="(если включены оба свойства, предмет - стекло)", foreground="gray").pack(anchor="w")
    ttk.Label(tab_mat, text="\nЗеркальная стена").pack(anchor="w")
    wall_box = ttk.Combobox(tab_mat, values=list(WALLS), state="readonly", width=22)
    wall_box.set("нет")
    wall_box.pack(anchor="w", pady=2)
    wall_box.bind("<<ComboboxSelected>>", schedule)

    # --- свет ---
    ttk.Label(tab_light, text="Источник света 1 (положение)").pack(anchor="w")
    slider(tab_light, "l1x", "X", LO + 0.1, HI - 0.1, 0.0)
    slider(tab_light, "l1y", "Y", LO + 0.1, HI - 0.1, 1.75)
    slider(tab_light, "l1z", "Z", LO + 0.1, HI - 0.1, -0.3)
    check(tab_light, "Включить источник света 2", light2_on)
    slider(tab_light, "l2x", "X", LO + 0.1, HI - 0.1, -1.2)
    slider(tab_light, "l2y", "Y", LO + 0.1, HI - 0.1, 0.4)
    slider(tab_light, "l2z", "Z", LO + 0.1, HI - 0.1, 0.8)

    ttk.Button(left, text="Построить", command=draw).pack(fill="x", pady=(8, 2))
    ttk.Button(left, text="Сохранить PNG...", command=save).pack(fill="x", pady=2)
    status = ttk.Label(left, text="")
    status.pack(anchor="w")

    window.after(100, draw)
    window.mainloop()


if __name__ == "__main__":
    main()
