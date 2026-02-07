# Eddie's Tic-Tac-Toe Experiment

A 4×4 Tic-Tac-Toe game built in C++ using Win32 GDI — no dependencies beyond Windows.

## Features
- **Dynamic grid size** (3×3 to 5×5) and configurable win condition
- **Player vs Player** and **Player vs AI** modes
- **Three AI difficulties**: Celia Mode (Easy), Medium, and Hard (minimax with alpha-beta pruning)
- **Four themes**: Dark, Minimalist, Colorful, and Seahawks 🏈
- In-window menu, game over screen with Play Again / Main Menu
- Double-buffered rendering, hover effects, custom icon

## How to Play
Download `TicTacToe.exe` and double-click — no install needed. Windows only.

> **Note:** Windows SmartScreen may show a warning since the exe is unsigned. Click "More info" → "Run anyway".

## Building from Source
Requires Visual Studio 2022 Build Tools with C++ workload.

```
vcvarsall.bat x64
cd TicTacToe_vF
rc /fo resource.res resource.rc
cl /EHsc /O2 /Fe:TicTacToe.exe main.cpp resource.res user32.lib gdi32.lib
```

## Controls
- **Mouse click** to place X or O
- **R** to restart the current game
- **Esc** to return to the main menu
