"""Корнуэльская комната. Обратная трассировка лучей по лекции 13, слайды 27–43."""

from concurrent.futures import ThreadPoolExecutor
from dataclasses import dataclass
import math
import tkinter as tk
from tkinter import ttk

import numpy as np


EPS = 1e-5
DEPTH = 8
ROOM_MIN, ROOM_MAX = -2.0, 2.0
WALL_NAMES = ("Левая", "Правая", "Пол", "Потолок", "Задняя", "Передняя")
WALL_NORMALS = np.array(((1, 0, 0), (-1, 0, 0), (0, 1, 0),
                         (0, -1, 0), (0, 0, 1), (0, 0, -1)), dtype=float)
WALL_COLORS = np.array(((0.75, 0.13, 0.12), (0.13, 0.65, 0.18),
                        (0.75, 0.75, 0.75), (0.75, 0.75, 0.75),
                        (0.75, 0.75, 0.75), (0.75, 0.75, 0.75)))


@dataclass(frozen=True)
class Object:
    name: str
    kind: str
    center: tuple
    size: float  # Радиус шара или половина стороны куба.
    color: tuple


OBJECTS = (
    Object("Шар 1", "sphere", (-1.05, -1.43, -1.1), 0.57, (0.28, 0.48, 0.86)),
    Object("Шар 2", "sphere", (0.9, -1.5, 0.4), 0.5, (0.9, 0.65, 0.17)),
    Object("Куб 1", "cube", (0.95, -1.4, -1.1), 0.6, (0.8, 0.8, 0.8)),
    Object("Куб 2", "cube", (-0.85, -1.58, 0.4), 0.42, (0.8, 0.35, 0.15)),
)


def unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-15)


def dot(a, b):
    return np.sum(a * b, axis=-1)


def reflect(direction, normal):
    # Лекция, слайд 32: R = I - 2 N (N · I).
    return direction - 2 * dot(direction, normal)[:, None] * normal


def box_interval(origin, direction, low, high):
    """Пересечение с тремя парами плоскостей; параллельные лучи учтены явно."""
    parallel = np.abs(direction) < 1e-12
    safe = np.where(parallel, 1.0, direction)
    a, b = (low - origin) / safe, (high - origin) / safe
    near = np.where(parallel, -np.inf, np.minimum(a, b))
    far = np.where(parallel, np.inf, np.maximum(a, b))
    outside = np.any(parallel & ((origin < low) | (origin > high)), axis=1)
    return near.max(axis=1), far.min(axis=1), outside


def object_distance(obj, origin, direction):
    relative = origin - obj.center
    if obj.kind == "sphere":
        b = dot(relative, direction)
        discriminant = b * b - dot(relative, relative) + obj.size ** 2
        root = np.sqrt(np.maximum(discriminant, 0))
        near, far = -b - root, -b + root
        valid = discriminant >= 0
    else:
        near, far, outside = box_interval(relative, direction, -obj.size, obj.size)
        valid = (near <= far) & ~outside
    distance = np.where(near > EPS, near, far)  # Также выход из прозрачного тела.
    return np.where(valid & (distance > EPS), distance, np.inf)


def room_intersection(origin, direction):
    """Замкнутый куб: все шесть граней участвуют и в первичных, и во вторичных лучах."""
    _, far, outside = box_interval(origin, direction, ROOM_MIN, ROOM_MAX)
    point = origin + far[:, None] * direction
    axis = np.argmax(np.abs(point), axis=1)
    wall = 2 * axis + (point[np.arange(len(point)), axis] > 0)
    # Нулевое расстояние нужно при выходе из прозрачного тела прямо на пол:
    # его нижняя грань и грань комнаты совпадают.
    return np.where(~outside & (far >= -EPS), np.maximum(far, 0), np.inf), wall


def coefficients(mirror, transparent):
    """Свойства независимы: при совместном включении оба вклада сохраняются."""
    if transparent:
        return (0.35 if mirror else 0.0), (0.6 if mirror else 0.96)
    return (0.85 if mirror else 0.0), 0.0


def default_settings():
    return {"mirror": (False,) * 4, "transparent": (False,) * 4,
            "wall": -1, "light2": False, "position": (-1.3, 0.8, 1.0)}


def shadow(origin, direction, distance, settings):
    # Слайды 29–31: непрозрачный объект блокирует свет, прозрачный ослабляет.
    visibility = np.ones(len(origin))
    for i, obj in enumerate(OBJECTS):
        blocked = object_distance(obj, origin, direction) < distance - EPS
        transmission = coefficients(settings["mirror"][i], settings["transparent"][i])[1]
        visibility[blocked] *= transmission
    return visibility


def trace(origin, direction, settings, depth=0):
    count = len(origin)
    if count == 0:
        return np.zeros((0, 3))
    distance, wall = room_intersection(origin, direction)
    hit = np.full(count, -1, dtype=int)
    for i, obj in enumerate(OBJECTS):
        candidate = object_distance(obj, origin, direction)
        # На совпадающих гранях сначала обрабатываем выход из тела,
        # затем пол. Иначе погрешность сравнения случайно пропускает
        # преломление на части пикселей и создаёт крап на прозрачном кубе.
        closer = np.isfinite(candidate) & (candidate <= distance + EPS)
        distance[closer], hit[closer] = candidate[closer], i
    finite = np.isfinite(distance)
    if not finite.all():
        color = np.zeros((count, 3))
        color[finite] = trace(origin[finite], direction[finite], settings, depth)
        return color
    point = origin + direction * distance[:, None]
    normal, base = WALL_NORMALS[wall].copy(), WALL_COLORS[wall].copy()
    kr = np.where((hit == -1) & (wall == settings["wall"]), 0.9, 0.0)
    kt = np.zeros(count)
    for i, obj in enumerate(OBJECTS):
        mask = hit == i
        if not mask.any():
            continue
        local = point[mask] - obj.center
        if obj.kind == "sphere":
            normal[mask] = unit(local)
        else:
            axis = np.argmax(np.abs(local), axis=1)
            n = np.zeros_like(local)
            n[np.arange(len(n)), axis] = np.sign(local[np.arange(len(n)), axis])
            normal[mask] = n
        base[mask] = obj.color
        kr[mask], kt[mask] = coefficients(settings["mirror"][i], settings["transparent"][i])

    exiting = dot(direction, normal) > 0
    normal[exiting] *= -1
    # Цветное стекло поглощает часть света на пути внутри тела.
    # Фильтр применяется при выходе, один раз за пройденный отрезок,
    # поэтому оттенок зависит от толщины, а не от количества поверхностей.
    medium_filter = np.ones_like(base)
    in_glass = exiting & (kt > 0)
    medium_filter[in_glass] = np.exp(
        -0.9 * (1 - base[in_glass]) * distance[in_glass, None])
    # Локальная модель diffuse + specular и ambient, как на слайде 30.
    local_color = 0.10 * base
    specular = np.zeros_like(base)
    lights = [(np.array((0.0, 1.65, 0.3)), 1.25)]
    if settings["light2"]:
        lights.append((np.array(settings["position"]), 0.75))
    for position, intensity in lights:
        delta = position - point
        length = np.linalg.norm(delta, axis=1)
        light = unit(delta)
        cosine = np.maximum(dot(normal, light), 0)
        visible = np.zeros(count)
        mask = cosine > 0
        visible[mask] = shadow(point[mask] + normal[mask] * (4 * EPS),
                               light[mask], length[mask], settings)
        power = intensity * visible / (1 + 0.08 * length ** 2)
        highlight = np.maximum(dot(reflect(-light, normal), -direction), 0) ** 60
        local_color += power[:, None] * base * cosine[:, None]
        # Поверхностный блик сохраняется и у прозрачного материала.
        specular += (0.15 * power * highlight * (hit >= 0))[:, None]

    # Слайд 37: I = I_local + kr * I_reflection + kt * I_refraction.
    # Диффузная доля уменьшается при передаче энергии во вторичные лучи.
    color = (1 - kr - kt)[:, None] * local_color + specular
    if depth >= DEPTH:  # Слайд 43: ограничиваем число итераций.
        return color * medium_filter

    transmitted = np.zeros_like(direction)
    mask = kt > 0
    if mask.any():
        # Слайд 33: преломление при n1/n2, с учётом входа и выхода из тела.
        eta = np.where(exiting[mask], 1.5, 1 / 1.5)
        cosine = -dot(direction[mask], normal[mask])
        discriminant = 1 - eta ** 2 * (1 - cosine ** 2)
        transmitted[mask] = (eta[:, None] * direction[mask]
                             + (eta * cosine - np.sqrt(np.maximum(discriminant, 0)))[:, None]
                             * normal[mask])
        total = np.flatnonzero(mask)[discriminant < 0]
        kr[total] += kt[total]  # Полное внутреннее отражение.
        kt[total] = 0
    for weight, rays in ((kr, reflect(direction, normal)), (kt, transmitted)):
        mask = weight > 0
        if mask.any():
            rays = unit(rays[mask])
            # У стоящего на полу прозрачного тела нижняя грань совпадает с полом.
            # Смещение не должно переносить начало луча за замкнутую комнату.
            next_origin = point[mask] + rays * (4 * EPS)
            outside = np.any((next_origin < ROOM_MIN) | (next_origin > ROOM_MAX), axis=1)
            # В месте контакта начинаем на самой грани комнаты. Перенос
            # обратно внутрь куба привёл бы к повторным попаданиям в его дно.
            next_origin[outside] = np.clip(point[mask][outside], ROOM_MIN, ROOM_MAX)
            color[mask] += weight[mask, None] * trace(
                next_origin, rays, settings, depth + 1)
    return color * medium_filter


def render(settings, size=480):
    """Первичный луч через центр каждого пикселя (слайды 26–27)."""
    camera = np.array((0, 0.5, 1.95))  # Передняя грань z=2 остаётся за камерой.
    forward = unit(np.array((0, -0.4, -1.0)))
    right = unit(np.cross(forward, np.array((0, 1, 0))))
    up = np.cross(right, forward)
    scale = math.tan(math.radians(90) / 2)
    coordinates = (2 * (np.arange(size) + 0.5) / size - 1) * scale
    image = np.empty((size, size, 3), dtype=np.uint8)
    # Пачки строк ограничивают расход памяти при разветвлении дерева лучей.
    for start in range(0, size, 24):
        stop = min(start + 24, size)
        x, y = np.meshgrid(coordinates, -coordinates[start:stop])
        direction = unit((forward + x[..., None] * right + y[..., None] * up).reshape(-1, 3))
        origin = np.broadcast_to(camera, direction.shape)
        color = trace(origin, direction, settings).reshape(stop - start, size, 3)
        image[start:stop] = (np.clip(color, 0, 1) ** (1 / 2.2) * 255).astype(np.uint8)
    return image


class App:
    def __init__(self, root):
        self.root = root
        root.title("Корнуэльская комната")
        root.resizable(False, False)
        self.executor = ThreadPoolExecutor(max_workers=1)
        self.future = None
        panel = ttk.Frame(root, padding=12)
        panel.pack(side="left", fill="y")
        self.picture = ttk.Label(root, padding=8)
        self.picture.pack(side="right")
        self.mirror = [tk.BooleanVar() for _ in OBJECTS]
        self.transparent = [tk.BooleanVar() for _ in OBJECTS]
        ttk.Label(panel, text="Объект").grid(row=0, column=0, sticky="w")
        ttk.Label(panel, text="Зеркало").grid(row=0, column=1)
        ttk.Label(panel, text="Прозрачность").grid(row=0, column=2)
        for i, obj in enumerate(OBJECTS, 1):
            ttk.Label(panel, text=obj.name).grid(row=i, column=0, sticky="w", pady=5)
            ttk.Checkbutton(panel, variable=self.mirror[i - 1]).grid(row=i, column=1)
            ttk.Checkbutton(panel, variable=self.transparent[i - 1]).grid(row=i, column=2)
        ttk.Label(panel, text="Зеркальная стена").grid(row=5, columnspan=3, sticky="w", pady=(16, 4))
        self.wall = ttk.Combobox(panel, values=("Нет",) + WALL_NAMES, state="readonly")
        self.wall.current(0)
        self.wall.grid(row=6, columnspan=3, sticky="ew")
        self.second = tk.BooleanVar()
        ttk.Checkbutton(panel, text="Второй точечный источник", variable=self.second).grid(
            row=7, columnspan=3, sticky="w", pady=(20, 4))
        self.position = []
        for row, axis, value in zip(range(8, 11), "XYZ", (-1.3, 0.8, 1.0)):
            slider = tk.Scale(panel, label=axis, from_=-1.9, to=1.9, resolution=0.1,
                              orient="horizontal", length=260)
            slider.set(value)
            slider.grid(row=row, columnspan=3, sticky="ew")
            self.position.append(slider)
        self.button = ttk.Button(panel, text="Построить", command=self.draw)
        self.button.grid(row=11, columnspan=3, sticky="ew", pady=(12, 4))
        self.status = ttk.Label(panel, text="")
        self.status.grid(row=12, columnspan=3, sticky="w")
        root.protocol("WM_DELETE_WINDOW", self.close)
        self.draw()

    def draw(self):
        settings = {"mirror": tuple(v.get() for v in self.mirror),
                    "transparent": tuple(v.get() for v in self.transparent),
                    "wall": self.wall.current() - 1, "light2": self.second.get(),
                    "position": tuple(v.get() for v in self.position)}
        self.button.state(["disabled"])
        self.status.config(text="Построение…")
        self.future = self.executor.submit(render, settings)
        self.root.after(50, self.poll)

    def poll(self):
        if not self.future.done():
            self.root.after(50, self.poll)
            return
        try:
            image = self.future.result()
            height, width = image.shape[:2]
            self.photo = tk.PhotoImage(data=f"P6 {width} {height} 255\n".encode() + image.tobytes())
            self.picture.config(image=self.photo)
            self.status.config(text="Готово")
        except Exception as error:
            self.status.config(text=f"Ошибка: {error}")
        self.button.state(["!disabled"])

    def close(self):
        self.executor.shutdown(wait=False, cancel_futures=True)
        self.root.destroy()


if __name__ == "__main__":
    window = tk.Tk()
    App(window)
    window.mainloop()
