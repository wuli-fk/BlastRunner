# Blast Runner

A side-scrolling run-and-gun platformer written in C/C++ (C++/CLI, Windows Forms) for the course
*Computer Programming and Application*, National Central University.

Team: 王奕晴, 簡珮慈

## How to build and run

1. Open `BlastRunner.sln` in Visual Studio 2022
   (workloads: *Desktop development with C++* and *C++/CLI support*).
2. Make sure `level1.dat` and `level2.dat` are in the project folder (next to `Form1.h`).
3. Press **F5**.

## Controls

| Key | Action |
|---|---|
| Left / Right | move |
| Space | jump |
| Z (hold) | shoot |
| 1 / 2 / 3 | pistol / shotgun / machine gun |
| P | pause |
| F1 | algorithm view (BFS paths, lines of sight) |
| Esc | back to level select |

## Features

- Two levels loaded from text files (`level1.dat`, `level2.dat`), battle zones with enemy waves,
  rewards based on clear time, and a two-phase boss.
- Weapons: pistol, shotgun (5-bullet fan), machine gun; weapons carry over to the next level.
- Enemies: Patroller (charges), Chaser (ghost, ambush and leap), Shooter, Boss.
- Progress (unlocked levels, top-5 times, carried weapons) is saved in `save.dat`.

## Algorithms

| Algorithm | Used for | File |
|---|---|---|
| BFS on the tile map (walk / drop / jump edges) | Chaser path finding | `enemy.cpp` |
| DDA ray casting (Amanatides & Woo) | Shooter line of sight, light and shadows | `map.cpp` |
| Insertion sort | top-5 clear times | `level.cpp` |

## Source files

| File | Module |
|---|---|
| `map.h/.cpp` | tile map, collision, camera, ray casting |
| `player.h/.cpp` | movement, gravity, jumping, HP |
| `weapon.h/.cpp` | weapons, ammunition, bullets |
| `enemy.h/.cpp` | enemy behaviors, boss, path finding |
| `level.h/.cpp` | level files, battle zones, rewards, save file |
| `Form1.h`, `Form1.cpp` | game loop, input, drawing, menus |

## Libraries

Only Windows Forms / GDI+ from the .NET Framework (Microsoft), used for the window, timer,
keyboard input and drawing. No other libraries are used.
