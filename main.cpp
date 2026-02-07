#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <cstring>
#include <cstdio>
#include <cstdlib>
#include <climits>
#include "resource.h"

// --- Layout Constants ---
static int g_gridSize   = 4;
static int g_winLength  = 4;
static const int MARGIN     = 40;
static const int STATUS_BAR_H = 48;
static const int WIN_W      = 600;
static const int WIN_H      = 750;
static const int TIMER_AI   = 1;

// --- Enums ---
enum ScreenState { SCREEN_MENU, SCREEN_GAME, SCREEN_GAME_OVER };
enum GameMode    { MODE_PVP, MODE_AI };
enum AIDifficulty{ AI_CELIA, AI_MEDIUM, AI_HARD };
enum ThemeID     { THEME_DARK, THEME_MINIMALIST, THEME_COLORFUL, THEME_SEAHAWKS, THEME_COUNT };

// --- Theme ---
struct Theme {
    COLORREF background, gridLines, xColor, oColor, accentColor, textColor;
    COLORREF buttonBg, buttonBgHover, buttonBgSelected, buttonText, buttonBorder;
};

static const Theme g_themes[THEME_COUNT] = {
    // Dark/Modern
    { RGB(30,30,46), RGB(100,100,140), RGB(255,100,100), RGB(100,180,255),
      RGB(180,130,255), RGB(220,220,230),
      RGB(50,50,70), RGB(70,70,100), RGB(90,60,140), RGB(220,220,230), RGB(100,100,140) },
    // Clean Minimalist
    { RGB(245,245,245), RGB(60,60,60), RGB(220,50,50), RGB(50,100,220),
      RGB(80,80,80), RGB(30,30,30),
      RGB(220,220,220), RGB(200,200,200), RGB(170,170,170), RGB(30,30,30), RGB(120,120,120) },
    // Colorful/Playful
    { RGB(255,250,230), RGB(80,60,40), RGB(230,80,50), RGB(50,160,80),
      RGB(255,180,0), RGB(50,40,30),
      RGB(255,220,150), RGB(255,200,100), RGB(255,180,0), RGB(50,40,30), RGB(180,130,50) },
    // Seahawks
    { RGB(0,34,68), RGB(105,190,40), RGB(105,190,40), RGB(165,172,175),
      RGB(0,94,184), RGB(255,255,255),
      RGB(0,50,90), RGB(0,70,120), RGB(0,94,184), RGB(255,255,255), RGB(105,190,40) },
};

static const char* g_themeNames[THEME_COUNT] = { "Dark", "Minimalist", "Colorful", "Seahawks" };

// --- Button Hit-Test Rect ---
struct BtnRect { RECT rc; int id; };

// Button IDs for menu
enum {
    BTN_MODE_PVP = 1, BTN_MODE_AI,
    BTN_DIFF_CELIA, BTN_DIFF_MEDIUM, BTN_DIFF_HARD,
    BTN_THEME_DARK, BTN_THEME_MINI, BTN_THEME_COLOR, BTN_THEME_SEA,
    BTN_START,
    BTN_PLAY_AGAIN, BTN_MAIN_MENU,
    BTN_GRID_MINUS, BTN_GRID_PLUS,
    BTN_WIN_MINUS, BTN_WIN_PLUS,
};

// --- Game State ---
static ScreenState g_screen   = SCREEN_MENU;
static GameMode    g_mode     = MODE_PVP;
static AIDifficulty g_diff    = AI_CELIA;
static ThemeID     g_themeId  = THEME_MINIMALIST;

static char board[5][5];
static char currentPlayer = 'X';
static bool gameOver      = false;
static char winner        = '\0';
static char humanMark     = 'X';
static char aiMark        = 'O';
static bool aiThinking    = false;

// Hover tracking
static int  hoverCellR = -1, hoverCellC = -1;
static int  hoverBtnId = -1;

// Buttons for current screen (rebuilt each paint)
static BtnRect g_buttons[24];
static int     g_btnCount = 0;

// --- Forward Declarations ---
LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
void ResetBoard();
char CheckWinner();
bool IsBoardFull();
int  CountEmpty();
void DoAIMove(HWND hwnd);
int  Minimax(char b[5][5], int depth, int alpha, int beta, bool isMax, char aiM, char huM);
void CeliaAI(int &bestR, int &bestC);
void MediumAI(int &bestR, int &bestC);
void HardAI(int &bestR, int &bestC);
static const Theme& T() { return g_themes[g_themeId]; }

// --- Helpers ---
static COLORREF Darken(COLORREF c, int amt) {
    int r = GetRValue(c) - amt; if (r < 0) r = 0;
    int g = GetGValue(c) - amt; if (g < 0) g = 0;
    int b = GetBValue(c) - amt; if (b < 0) b = 0;
    return RGB(r, g, b);
}

static COLORREF Blend(COLORREF c1, COLORREF c2, int alpha256) {
    int r = (GetRValue(c1) * (256 - alpha256) + GetRValue(c2) * alpha256) / 256;
    int g = (GetGValue(c1) * (256 - alpha256) + GetGValue(c2) * alpha256) / 256;
    int b = (GetBValue(c1) * (256 - alpha256) + GetBValue(c2) * alpha256) / 256;
    return RGB(r, g, b);
}

static HFONT MakeFont(int size, int weight = FW_NORMAL) {
    return CreateFontA(-size, 0, 0, 0, weight, FALSE, FALSE, FALSE,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, "Segoe UI");
}

static void AddBtn(RECT rc, int id) {
    if (g_btnCount < 24) { g_buttons[g_btnCount++] = { rc, id }; }
}

static void DrawButton(HDC hdc, RECT rc, const char* text, bool selected, bool hovered, int fontSize = 20) {
    COLORREF bg = selected ? T().buttonBgSelected : (hovered ? T().buttonBgHover : T().buttonBg);
    HBRUSH br = CreateSolidBrush(bg);
    FillRect(hdc, &rc, br);
    DeleteObject(br);

    int penW = selected ? 3 : 1;
    HPEN pen = CreatePen(PS_SOLID, penW, T().buttonBorder);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Rectangle(hdc, rc.left, rc.top, rc.right, rc.bottom);
    SelectObject(hdc, oldBr);
    SelectObject(hdc, oldPen);
    DeleteObject(pen);

    HFONT font = MakeFont(fontSize, FW_SEMIBOLD);
    HFONT oldFont = (HFONT)SelectObject(hdc, font);
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, T().buttonText);
    DrawTextA(hdc, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, oldFont);
    DeleteObject(font);
}

static int HitTestBtn(int mx, int my) {
    POINT pt = { mx, my };
    for (int i = 0; i < g_btnCount; i++) {
        if (PtInRect(&g_buttons[i].rc, pt)) return g_buttons[i].id;
    }
    return -1;
}

// --- Menu Background Graphic ---
static void DrawMenuBackground(HDC hdc) {
    const Theme& t = T();
    // Draw a faded tic-tac-toe grid + X/O marks as a watermark behind the menu
    int gridCellSz = 100;
    int gridPx = gridCellSz * 3;
    int ox = (WIN_W - gridPx) / 2;
    int oy = (WIN_H - gridPx) / 2 + 30;

    // Subtle grid color (blend toward background)
    COLORREF gridC = Blend(t.background, t.gridLines, 40);
    HPEN gridPen = CreatePen(PS_SOLID, 3, gridC);
    HPEN oldPen = (HPEN)SelectObject(hdc, gridPen);
    for (int i = 1; i < 3; i++) {
        int x = ox + i * gridCellSz;
        MoveToEx(hdc, x, oy, nullptr); LineTo(hdc, x, oy + gridPx);
        int y = oy + i * gridCellSz;
        MoveToEx(hdc, ox, y, nullptr); LineTo(hdc, ox + gridPx, y);
    }
    SelectObject(hdc, oldPen); DeleteObject(gridPen);

    // Faded X marks
    COLORREF xC = Blend(t.background, t.xColor, 35);
    HPEN xPen = CreatePen(PS_SOLID, 4, xC);
    oldPen = (HPEN)SelectObject(hdc, xPen);
    // X in cell (0,0)
    int pad = 22;
    MoveToEx(hdc, ox+pad, oy+pad, nullptr); LineTo(hdc, ox+gridCellSz-pad, oy+gridCellSz-pad);
    MoveToEx(hdc, ox+gridCellSz-pad, oy+pad, nullptr); LineTo(hdc, ox+pad, oy+gridCellSz-pad);
    // X in cell (1,2)
    int cx2 = ox + 2*gridCellSz, cy2 = oy + 1*gridCellSz;
    MoveToEx(hdc, cx2+pad, cy2+pad, nullptr); LineTo(hdc, cx2+gridCellSz-pad, cy2+gridCellSz-pad);
    MoveToEx(hdc, cx2+gridCellSz-pad, cy2+pad, nullptr); LineTo(hdc, cx2+pad, cy2+gridCellSz-pad);
    // X in cell (2,1)
    int cx3 = ox + 1*gridCellSz, cy3 = oy + 2*gridCellSz;
    MoveToEx(hdc, cx3+pad, cy3+pad, nullptr); LineTo(hdc, cx3+gridCellSz-pad, cy3+gridCellSz-pad);
    MoveToEx(hdc, cx3+gridCellSz-pad, cy3+pad, nullptr); LineTo(hdc, cx3+pad, cy3+gridCellSz-pad);
    SelectObject(hdc, oldPen); DeleteObject(xPen);

    // Faded O marks
    COLORREF oC = Blend(t.background, t.oColor, 35);
    HPEN oPen = CreatePen(PS_SOLID, 4, oC);
    oldPen = (HPEN)SelectObject(hdc, oPen);
    HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    // O in cell (0,2)
    int opad = 20;
    Ellipse(hdc, ox+2*gridCellSz+opad, oy+opad, ox+3*gridCellSz-opad, oy+gridCellSz-opad);
    // O in cell (1,1) - center
    Ellipse(hdc, ox+gridCellSz+opad, oy+gridCellSz+opad, ox+2*gridCellSz-opad, oy+2*gridCellSz-opad);
    // O in cell (2,0)
    Ellipse(hdc, ox+opad, oy+2*gridCellSz+opad, ox+gridCellSz-opad, oy+3*gridCellSz-opad);
    SelectObject(hdc, oldBr); SelectObject(hdc, oldPen); DeleteObject(oPen);
}

// --- Dynamic board metrics ---
static int CellSize() { return 480 / g_gridSize; }
static int BoardPx()  { return CellSize() * g_gridSize; }
static int BoardOX()  { return (WIN_W - BoardPx()) / 2; }
static int BoardOY()  { return MARGIN + 40; }

// --- Game Logic ---
void ResetBoard() {
    memset(board, 0, sizeof(board));
    currentPlayer = 'X';
    gameOver = false;
    winner = '\0';
    aiThinking = false;
}

bool IsBoardFull() {
    for (int r = 0; r < g_gridSize; r++)
        for (int c = 0; c < g_gridSize; c++)
            if (!board[r][c]) return false;
    return true;
}

int CountEmpty() {
    int n = 0;
    for (int r = 0; r < g_gridSize; r++)
        for (int c = 0; c < g_gridSize; c++)
            if (!board[r][c]) n++;
    return n;
}

// Generalized win detection using sliding window
static char CheckWinnerGeneral(char b[5][5], int gridSz, int winLen) {
    // Horizontal
    for (int r = 0; r < gridSz; r++) {
        for (int c = 0; c <= gridSz - winLen; c++) {
            if (b[r][c]) {
                bool match = true;
                for (int k = 1; k < winLen; k++) {
                    if (b[r][c+k] != b[r][c]) { match = false; break; }
                }
                if (match) return b[r][c];
            }
        }
    }
    // Vertical
    for (int c = 0; c < gridSz; c++) {
        for (int r = 0; r <= gridSz - winLen; r++) {
            if (b[r][c]) {
                bool match = true;
                for (int k = 1; k < winLen; k++) {
                    if (b[r+k][c] != b[r][c]) { match = false; break; }
                }
                if (match) return b[r][c];
            }
        }
    }
    // Diagonal (top-left to bottom-right)
    for (int r = 0; r <= gridSz - winLen; r++) {
        for (int c = 0; c <= gridSz - winLen; c++) {
            if (b[r][c]) {
                bool match = true;
                for (int k = 1; k < winLen; k++) {
                    if (b[r+k][c+k] != b[r][c]) { match = false; break; }
                }
                if (match) return b[r][c];
            }
        }
    }
    // Anti-diagonal (top-right to bottom-left)
    for (int r = 0; r <= gridSz - winLen; r++) {
        for (int c = winLen - 1; c < gridSz; c++) {
            if (b[r][c]) {
                bool match = true;
                for (int k = 1; k < winLen; k++) {
                    if (b[r+k][c-k] != b[r][c]) { match = false; break; }
                }
                if (match) return b[r][c];
            }
        }
    }
    return '\0';
}

char CheckWinner() {
    return CheckWinnerGeneral(board, g_gridSize, g_winLength);
}

// --- AI ---
static char CheckWinnerOn(char b[5][5]) {
    return CheckWinnerGeneral(b, g_gridSize, g_winLength);
}

static bool BoardFullOn(char b[5][5]) {
    for (int r = 0; r < g_gridSize; r++)
        for (int c = 0; c < g_gridSize; c++)
            if (!b[r][c]) return false;
    return true;
}

int Minimax(char b[5][5], int depth, int alpha, int beta, bool isMax, char aiM, char huM) {
    char w = CheckWinnerOn(b);
    if (w == aiM) return 100 + depth;
    if (w == huM) return -100 - depth;
    if (BoardFullOn(b) || depth <= 0) return 0;

    if (isMax) {
        int best = INT_MIN;
        for (int r = 0; r < g_gridSize; r++) for (int c = 0; c < g_gridSize; c++) {
            if (!b[r][c]) {
                b[r][c] = aiM;
                int val = Minimax(b, depth - 1, alpha, beta, false, aiM, huM);
                b[r][c] = '\0';
                if (val > best) best = val;
                if (best > alpha) alpha = best;
                if (beta <= alpha) return best;
            }
        }
        return best;
    } else {
        int best = INT_MAX;
        for (int r = 0; r < g_gridSize; r++) for (int c = 0; c < g_gridSize; c++) {
            if (!b[r][c]) {
                b[r][c] = huM;
                int val = Minimax(b, depth - 1, alpha, beta, true, aiM, huM);
                b[r][c] = '\0';
                if (val < best) best = val;
                if (best < beta) beta = best;
                if (beta <= alpha) return best;
            }
        }
        return best;
    }
}

void CeliaAI(int &bestR, int &bestC) {
    int empties[25][2]; int n = 0;
    for (int r = 0; r < g_gridSize; r++) for (int c = 0; c < g_gridSize; c++)
        if (!board[r][c]) { empties[n][0] = r; empties[n][1] = c; n++; }
    if (n > 0) { int pick = rand() % n; bestR = empties[pick][0]; bestC = empties[pick][1]; }
}

void MediumAI(int &bestR, int &bestC) {
    char opp = humanMark;
    // 1) Win
    for (int r = 0; r < g_gridSize; r++) for (int c = 0; c < g_gridSize; c++) {
        if (!board[r][c]) {
            board[r][c] = aiMark;
            if (CheckWinner() == aiMark) { bestR = r; bestC = c; board[r][c] = '\0'; return; }
            board[r][c] = '\0';
        }
    }
    // 2) Block
    for (int r = 0; r < g_gridSize; r++) for (int c = 0; c < g_gridSize; c++) {
        if (!board[r][c]) {
            board[r][c] = opp;
            if (CheckWinner() == opp) { bestR = r; bestC = c; board[r][c] = '\0'; return; }
            board[r][c] = '\0';
        }
    }
    // 3) Center-ish — dynamically generate center candidates
    int half = g_gridSize / 2;
    int centerCands[8][2]; int nc = 0;
    for (int r = half - 1; r <= half; r++) {
        for (int c = half - 1; c <= half; c++) {
            if (r >= 0 && r < g_gridSize && c >= 0 && c < g_gridSize) {
                centerCands[nc][0] = r; centerCands[nc][1] = c; nc++;
            }
        }
    }
    for (int i = 0; i < nc; i++)
        if (!board[centerCands[i][0]][centerCands[i][1]]) {
            bestR = centerCands[i][0]; bestC = centerCands[i][1]; return;
        }
    // 4) Random
    int empties[25][2]; int n = 0;
    for (int r = 0; r < g_gridSize; r++) for (int c = 0; c < g_gridSize; c++)
        if (!board[r][c]) { empties[n][0] = r; empties[n][1] = c; n++; }
    if (n > 0) { int pick = rand() % n; bestR = empties[pick][0]; bestC = empties[pick][1]; }
}

void HardAI(int &bestR, int &bestC) {
    int bestVal = INT_MIN;
    bestR = -1; bestC = -1;
    char b[5][5];
    memcpy(b, board, sizeof(board));
    // Depth limit based on grid size
    int depthLimit = (g_gridSize == 3) ? 16 : (g_gridSize == 4) ? 12 : 8;
    for (int r = 0; r < g_gridSize; r++) for (int c = 0; c < g_gridSize; c++) {
        if (!b[r][c]) {
            b[r][c] = aiMark;
            int val = Minimax(b, depthLimit, INT_MIN, INT_MAX, false, aiMark, humanMark);
            b[r][c] = '\0';
            if (val > bestVal) { bestVal = val; bestR = r; bestC = c; }
        }
    }
}

void DoAIMove(HWND hwnd) {
    if (gameOver || currentPlayer != aiMark) { aiThinking = false; return; }
    int r = -1, c = -1;
    if (g_diff == AI_CELIA)       CeliaAI(r, c);
    else if (g_diff == AI_MEDIUM) MediumAI(r, c);
    else                          HardAI(r, c);
    if (r < 0) { aiThinking = false; return; }

    board[r][c] = aiMark;
    winner = CheckWinner();
    if (winner || IsBoardFull()) {
        gameOver = true;
        g_screen = SCREEN_GAME_OVER;
    } else {
        currentPlayer = humanMark;
    }
    aiThinking = false;
    InvalidateRect(hwnd, nullptr, FALSE);
}

// --- Drawing ---
static void DrawGrid(HDC hdc) {
    const Theme& t = T();
    int cellSize = CellSize();
    int boardPx = BoardPx();
    int ox = BoardOX();
    int oy = BoardOY();

    HPEN pen = CreatePen(PS_SOLID, 3, t.gridLines);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    for (int i = 1; i < g_gridSize; i++) {
        int x = ox + i * cellSize;
        MoveToEx(hdc, x, oy, nullptr); LineTo(hdc, x, oy + boardPx);
        int y = oy + i * cellSize;
        MoveToEx(hdc, ox, y, nullptr); LineTo(hdc, ox + boardPx, y);
    }
    HPEN borderPen = CreatePen(PS_SOLID, 4, t.gridLines);
    SelectObject(hdc, borderPen);
    MoveToEx(hdc, ox, oy, nullptr);
    LineTo(hdc, ox + boardPx, oy); LineTo(hdc, ox + boardPx, oy + boardPx);
    LineTo(hdc, ox, oy + boardPx); LineTo(hdc, ox, oy);
    SelectObject(hdc, oldPen);
    DeleteObject(pen); DeleteObject(borderPen);
}

static void DrawX(HDC hdc, int row, int col) {
    int cellSize = CellSize();
    int ox = BoardOX();
    int oy = BoardOY();
    int pad = cellSize / 6;
    int x0 = ox + col * cellSize + pad, y0 = oy + row * cellSize + pad;
    int x1 = ox + (col+1)*cellSize - pad, y1 = oy + (row+1)*cellSize - pad;
    HPEN pen = CreatePen(PS_SOLID, 5, T().xColor);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    MoveToEx(hdc, x0, y0, nullptr); LineTo(hdc, x1, y1);
    MoveToEx(hdc, x1, y0, nullptr); LineTo(hdc, x0, y1);
    SelectObject(hdc, oldPen); DeleteObject(pen);
}

static void DrawO(HDC hdc, int row, int col) {
    int cellSize = CellSize();
    int ox = BoardOX();
    int oy = BoardOY();
    int pad = cellSize / 6;
    int x0 = ox + col * cellSize + pad, y0 = oy + row * cellSize + pad;
    int x1 = ox + (col+1)*cellSize - pad, y1 = oy + (row+1)*cellSize - pad;
    HPEN pen = CreatePen(PS_SOLID, 5, T().oColor);
    HPEN oldPen = (HPEN)SelectObject(hdc, pen);
    HBRUSH oldBr = (HBRUSH)SelectObject(hdc, GetStockObject(NULL_BRUSH));
    Ellipse(hdc, x0, y0, x1, y1);
    SelectObject(hdc, oldPen); SelectObject(hdc, oldBr); DeleteObject(pen);
}

static void DrawBoard(HDC hdc, bool dimmed) {
    const Theme& t = T();
    int cellSize = CellSize();
    int ox = BoardOX();
    int oy = BoardOY();

    // Cell hover highlight
    if (!dimmed && g_screen == SCREEN_GAME && !aiThinking &&
        hoverCellR >= 0 && hoverCellR < g_gridSize && hoverCellC >= 0 && hoverCellC < g_gridSize &&
        !board[hoverCellR][hoverCellC]) {
        COLORREF hc = Blend(t.background, t.accentColor, 60);
        HBRUSH hbr = CreateSolidBrush(hc);
        RECT cr = { ox + hoverCellC * cellSize + 2, oy + hoverCellR * cellSize + 2,
                     ox + (hoverCellC+1)*cellSize - 1, oy + (hoverCellR+1)*cellSize - 1 };
        FillRect(hdc, &cr, hbr);
        DeleteObject(hbr);
    }

    DrawGrid(hdc);
    for (int r = 0; r < g_gridSize; r++)
        for (int c = 0; c < g_gridSize; c++) {
            if (board[r][c] == 'X') DrawX(hdc, r, c);
            else if (board[r][c] == 'O') DrawO(hdc, r, c);
        }
}

static void DrawGameStatus(HDC hdc) {
    const Theme& t = T();
    int boardPx = BoardPx();
    int oy = BoardOY();
    RECT rc = { 0, oy + boardPx + 8, WIN_W, oy + boardPx + 50 };

    HFONT font = MakeFont(24, FW_SEMIBOLD);
    HFONT oldFont = (HFONT)SelectObject(hdc, font);
    SetBkMode(hdc, TRANSPARENT);

    char msg[128];
    if (aiThinking) {
        SetTextColor(hdc, t.textColor);
        sprintf_s(msg, "AI is thinking...");
    } else {
        SetTextColor(hdc, currentPlayer == 'X' ? t.xColor : t.oColor);
        if (g_mode == MODE_AI) {
            sprintf_s(msg, "Your turn (%c)", humanMark);
        } else {
            sprintf_s(msg, "Player %c's turn", currentPlayer);
        }
    }
    DrawTextA(hdc, msg, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, oldFont); DeleteObject(font);
}

// --- Screen Painters ---
static void PaintMenu(HDC hdc) {
    const Theme& t = T();
    g_btnCount = 0;
    RECT client = { 0, 0, WIN_W, WIN_H };
    HBRUSH bg = CreateSolidBrush(t.background);
    FillRect(hdc, &client, bg); DeleteObject(bg);

    DrawMenuBackground(hdc);

    SetBkMode(hdc, TRANSPARENT);

    // Title
    HFONT titleFont = MakeFont(42, FW_BOLD);
    HFONT oldFont = (HFONT)SelectObject(hdc, titleFont);
    SetTextColor(hdc, t.textColor);
    RECT titleRc = { 0, 30, WIN_W, 90 };
    DrawTextA(hdc, "Tic-Tac-Toe", -1, &titleRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, oldFont); DeleteObject(titleFont);

    // Section label helper
    auto drawLabel = [&](const char* text, int y) {
        HFONT lf = MakeFont(16, FW_SEMIBOLD);
        HFONT of = (HFONT)SelectObject(hdc, lf);
        SetTextColor(hdc, t.textColor);
        RECT lr = { 0, y, WIN_W, y + 24 };
        DrawTextA(hdc, text, -1, &lr, DT_CENTER | DT_SINGLELINE);
        SelectObject(hdc, of); DeleteObject(lf);
    };

    // Game Mode
    drawLabel("Game Mode", 105);
    int bw = 200, bh = 44, gap = 20;
    int modeX = (WIN_W - bw * 2 - gap) / 2;
    int modeY = 130;
    RECT pvpRc = { modeX, modeY, modeX + bw, modeY + bh };
    RECT aiRc  = { modeX + bw + gap, modeY, modeX + bw*2 + gap, modeY + bh };
    AddBtn(pvpRc, BTN_MODE_PVP); AddBtn(aiRc, BTN_MODE_AI);
    DrawButton(hdc, pvpRc, "Player vs Player", g_mode == MODE_PVP, hoverBtnId == BTN_MODE_PVP);
    DrawButton(hdc, aiRc,  "Player vs AI",     g_mode == MODE_AI,  hoverBtnId == BTN_MODE_AI);

    // AI Difficulty (only if AI mode)
    int nextY = 190;
    if (g_mode == MODE_AI) {
        drawLabel("AI Difficulty", nextY);
        int dw = 130, dgap = 12;
        int totalDW = dw * 3 + dgap * 2;
        int diffX = (WIN_W - totalDW) / 2;
        int dy = nextY + 26;
        RECT celiaRc = { diffX, dy, diffX + dw, dy + bh };
        RECT medRc   = { diffX + dw + dgap, dy, diffX + dw*2 + dgap, dy + bh };
        RECT hardRc  = { diffX + dw*2 + dgap*2, dy, diffX + dw*3 + dgap*2, dy + bh };
        AddBtn(celiaRc, BTN_DIFF_CELIA); AddBtn(medRc, BTN_DIFF_MEDIUM); AddBtn(hardRc, BTN_DIFF_HARD);
        DrawButton(hdc, celiaRc, "", g_diff == AI_CELIA, hoverBtnId == BTN_DIFF_CELIA, 14);
        // Two-line label for Celia button
        {
            HFONT cf = MakeFont(13, FW_SEMIBOLD);
            HFONT of = (HFONT)SelectObject(hdc, cf);
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, T().buttonText);
            RECT line1 = celiaRc; line1.bottom = celiaRc.top + bh / 2 + 2;
            DrawTextA(hdc, "Celia Mode", -1, &line1, DT_CENTER | DT_BOTTOM | DT_SINGLELINE);
            RECT line2 = celiaRc; line2.top = celiaRc.top + bh / 2 + 1;
            DrawTextA(hdc, "(Easy)", -1, &line2, DT_CENTER | DT_TOP | DT_SINGLELINE);
            SelectObject(hdc, of); DeleteObject(cf);
        }
        DrawButton(hdc, medRc,  "Medium", g_diff == AI_MEDIUM, hoverBtnId == BTN_DIFF_MEDIUM, 16);
        DrawButton(hdc, hardRc, "Hard",   g_diff == AI_HARD,   hoverBtnId == BTN_DIFF_HARD, 16);
        nextY = dy + bh + 14;
    }

    // Grid Size selector
    drawLabel("Grid Size", nextY);
    int selY = nextY + 24;
    int btnSz = 36;
    int selCenterX = WIN_W / 2;
    RECT gridMinusRc = { selCenterX - 90, selY, selCenterX - 90 + btnSz, selY + btnSz };
    RECT gridPlusRc  = { selCenterX + 90 - btnSz, selY, selCenterX + 90, selY + btnSz };
    AddBtn(gridMinusRc, BTN_GRID_MINUS);
    AddBtn(gridPlusRc, BTN_GRID_PLUS);
    DrawButton(hdc, gridMinusRc, "-", false, hoverBtnId == BTN_GRID_MINUS, 20);
    DrawButton(hdc, gridPlusRc,  "+", false, hoverBtnId == BTN_GRID_PLUS, 20);
    // Value text between buttons
    {
        char valText[16];
        sprintf_s(valText, "%d\xD7%d", g_gridSize, g_gridSize);
        HFONT vf = MakeFont(20, FW_SEMIBOLD);
        HFONT of = (HFONT)SelectObject(hdc, vf);
        SetTextColor(hdc, t.textColor);
        RECT valRc = { selCenterX - 50, selY, selCenterX + 50, selY + btnSz };
        DrawTextA(hdc, valText, -1, &valRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, of); DeleteObject(vf);
    }
    nextY = selY + btnSz + 10;

    // Win Condition selector
    drawLabel("Win Condition", nextY);
    selY = nextY + 24;
    RECT winMinusRc = { selCenterX - 90, selY, selCenterX - 90 + btnSz, selY + btnSz };
    RECT winPlusRc  = { selCenterX + 90 - btnSz, selY, selCenterX + 90, selY + btnSz };
    AddBtn(winMinusRc, BTN_WIN_MINUS);
    AddBtn(winPlusRc, BTN_WIN_PLUS);
    DrawButton(hdc, winMinusRc, "-", false, hoverBtnId == BTN_WIN_MINUS, 20);
    DrawButton(hdc, winPlusRc,  "+", false, hoverBtnId == BTN_WIN_PLUS, 20);
    {
        char valText[32];
        sprintf_s(valText, "%d in a row", g_winLength);
        HFONT vf = MakeFont(20, FW_SEMIBOLD);
        HFONT of = (HFONT)SelectObject(hdc, vf);
        SetTextColor(hdc, t.textColor);
        RECT valRc = { selCenterX - 60, selY, selCenterX + 60, selY + btnSz };
        DrawTextA(hdc, valText, -1, &valRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        SelectObject(hdc, of); DeleteObject(vf);
    }
    nextY = selY + btnSz + 14;

    // Theme selection
    drawLabel("Theme", nextY);
    int tw = 115, th = 44, tgap = 12;
    int totalW = tw * THEME_COUNT + tgap * (THEME_COUNT - 1);
    int tx = (WIN_W - totalW) / 2;
    int ty = nextY + 26;
    int thBtnIds[] = { BTN_THEME_DARK, BTN_THEME_MINI, BTN_THEME_COLOR, BTN_THEME_SEA };
    for (int i = 0; i < THEME_COUNT; i++) {
        RECT tr = { tx + i * (tw + tgap), ty, tx + i * (tw + tgap) + tw, ty + th };
        AddBtn(tr, thBtnIds[i]);
        DrawButton(hdc, tr, g_themeNames[i], (int)g_themeId == i, hoverBtnId == thBtnIds[i], 16);
    }
    nextY = ty + th + 18;

    // Start Game button
    int sw = 220, sh = 50;
    RECT startRc = { (WIN_W - sw) / 2, nextY, (WIN_W + sw) / 2, nextY + sh };
    AddBtn(startRc, BTN_START);
    DrawButton(hdc, startRc, "Start Game", false, hoverBtnId == BTN_START);
}

static void PaintGame(HDC hdc) {
    const Theme& t = T();
    g_btnCount = 0;
    RECT client = { 0, 0, WIN_W, WIN_H };
    HBRUSH bg = CreateSolidBrush(t.background);
    FillRect(hdc, &client, bg); DeleteObject(bg);

    DrawBoard(hdc, false);
    DrawGameStatus(hdc);
}

static void PaintGameOver(HDC hdc) {
    const Theme& t = T();
    g_btnCount = 0;
    RECT client = { 0, 0, WIN_W, WIN_H };

    // Dimmed background
    COLORREF dimBg = Darken(t.background, 20);
    HBRUSH bg = CreateSolidBrush(dimBg);
    FillRect(hdc, &client, bg); DeleteObject(bg);

    DrawBoard(hdc, true);

    // Overlay
    COLORREF overlayC = Blend(dimBg, RGB(0,0,0), 80);
    HBRUSH overlay = CreateSolidBrush(overlayC);
    int boardBottom = BoardOY() + BoardPx();
    int overTop = BoardOY() + BoardPx() / 2 - 60;
    int overBot = boardBottom + 80;
    RECT overRc = { 0, overTop, WIN_W, overBot };
    FillRect(hdc, &overRc, overlay); DeleteObject(overlay);

    SetBkMode(hdc, TRANSPARENT);

    // Result text
    char msg[128];
    COLORREF resultColor = t.textColor;
    if (winner) {
        if (g_mode == MODE_AI) {
            if (winner == humanMark) { sprintf_s(msg, "You Win!"); resultColor = t.xColor; }
            else                     { sprintf_s(msg, "AI Wins!"); resultColor = t.oColor; }
        } else {
            sprintf_s(msg, "%c Wins!", winner);
            resultColor = (winner == 'X') ? t.xColor : t.oColor;
        }
    } else {
        sprintf_s(msg, "It's a Draw!");
    }

    HFONT bigFont = MakeFont(36, FW_BOLD);
    HFONT oldFont = (HFONT)SelectObject(hdc, bigFont);
    SetTextColor(hdc, resultColor);
    int textY = overTop + 20;
    RECT textRc = { 0, textY, WIN_W, textY + 50 };
    DrawTextA(hdc, msg, -1, &textRc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    SelectObject(hdc, oldFont); DeleteObject(bigFont);

    // Buttons
    int bw2 = 180, bh2 = 48, gap2 = 30;
    int bx = (WIN_W - bw2 * 2 - gap2) / 2;
    int by = textY + 60;
    RECT againRc = { bx, by, bx + bw2, by + bh2 };
    RECT menuRc  = { bx + bw2 + gap2, by, bx + bw2*2 + gap2, by + bh2 };
    AddBtn(againRc, BTN_PLAY_AGAIN);
    AddBtn(menuRc,  BTN_MAIN_MENU);
    DrawButton(hdc, againRc, "Play Again", false, hoverBtnId == BTN_PLAY_AGAIN);
    DrawButton(hdc, menuRc,  "Main Menu",  false, hoverBtnId == BTN_MAIN_MENU);
}

// --- Entry Point ---
int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE, LPSTR, int nCmdShow)
{
    srand((unsigned)GetTickCount());

    const char CLASS_NAME[] = "TicTacToeV3";
    WNDCLASSEXA wc = {};
    wc.cbSize        = sizeof(WNDCLASSEXA);
    wc.style         = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc   = WndProc;
    wc.hInstance      = hInstance;
    wc.hCursor       = LoadCursor(nullptr, IDC_HAND);
    wc.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH);
    wc.lpszClassName  = CLASS_NAME;
    wc.hIcon         = LoadIcon(hInstance, MAKEINTRESOURCE(IDI_APPICON));
    wc.hIconSm       = (HICON)LoadImage(hInstance, MAKEINTRESOURCE(IDI_APPICON), IMAGE_ICON, 16, 16, 0);
    RegisterClassExA(&wc);

    RECT rc = { 0, 0, WIN_W, WIN_H };
    AdjustWindowRect(&rc, WS_OVERLAPPEDWINDOW & ~(WS_THICKFRAME | WS_MAXIMIZEBOX), FALSE);

    HWND hwnd = CreateWindowExA(
        0, CLASS_NAME, "Tic-Tac-Toe",
        (WS_OVERLAPPEDWINDOW & ~(WS_THICKFRAME | WS_MAXIMIZEBOX)),
        CW_USEDEFAULT, CW_USEDEFAULT,
        rc.right - rc.left, rc.bottom - rc.top,
        nullptr, nullptr, hInstance, nullptr);
    if (!hwnd) return 1;

    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessage(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return (int)msg.wParam;
}

// --- Window Procedure ---
LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC hdc = BeginPaint(hwnd, &ps);
        RECT clientRect;
        GetClientRect(hwnd, &clientRect);
        HDC memDC = CreateCompatibleDC(hdc);
        HBITMAP memBM = CreateCompatibleBitmap(hdc, clientRect.right, clientRect.bottom);
        HBITMAP oldBM = (HBITMAP)SelectObject(memDC, memBM);

        switch (g_screen) {
        case SCREEN_MENU:      PaintMenu(memDC);     break;
        case SCREEN_GAME:      PaintGame(memDC);     break;
        case SCREEN_GAME_OVER: PaintGameOver(memDC); break;
        }

        BitBlt(hdc, 0, 0, clientRect.right, clientRect.bottom, memDC, 0, 0, SRCCOPY);
        SelectObject(memDC, oldBM);
        DeleteObject(memBM);
        DeleteDC(memDC);
        EndPaint(hwnd, &ps);
        return 0;
    }

    case WM_MOUSEMOVE: {
        int mx = LOWORD(lParam), my = HIWORD(lParam);
        int oldHoverBtn = hoverBtnId;
        int oldHR = hoverCellR, oldHC = hoverCellC;
        hoverBtnId = HitTestBtn(mx, my);

        if (g_screen == SCREEN_GAME) {
            int cellSize = CellSize();
            int ox = BoardOX(), oy = BoardOY();
            int col = (mx - ox) / cellSize, row = (my - oy) / cellSize;
            if (mx >= ox && my >= oy && col >= 0 && col < g_gridSize && row >= 0 && row < g_gridSize)
                { hoverCellR = row; hoverCellC = col; }
            else
                { hoverCellR = -1; hoverCellC = -1; }
        } else {
            hoverCellR = -1; hoverCellC = -1;
        }

        if (hoverBtnId != oldHoverBtn || hoverCellR != oldHR || hoverCellC != oldHC)
            InvalidateRect(hwnd, nullptr, FALSE);

        // Track mouse leave for hover reset
        TRACKMOUSEEVENT tme = { sizeof(tme), TME_LEAVE, hwnd, 0 };
        TrackMouseEvent(&tme);
        return 0;
    }

    case WM_MOUSELEAVE:
        hoverBtnId = -1; hoverCellR = -1; hoverCellC = -1;
        InvalidateRect(hwnd, nullptr, FALSE);
        return 0;

    case WM_LBUTTONDOWN: {
        int mx = LOWORD(lParam), my = HIWORD(lParam);
        int btn = HitTestBtn(mx, my);

        if (g_screen == SCREEN_MENU) {
            switch (btn) {
            case BTN_MODE_PVP:    g_mode = MODE_PVP; break;
            case BTN_MODE_AI:     g_mode = MODE_AI;  break;
            case BTN_DIFF_CELIA:  g_diff = AI_CELIA;  break;
            case BTN_DIFF_MEDIUM: g_diff = AI_MEDIUM; break;
            case BTN_DIFF_HARD:   g_diff = AI_HARD;   break;
            case BTN_THEME_DARK:  g_themeId = THEME_DARK; break;
            case BTN_THEME_MINI:  g_themeId = THEME_MINIMALIST; break;
            case BTN_THEME_COLOR: g_themeId = THEME_COLORFUL; break;
            case BTN_THEME_SEA:   g_themeId = THEME_SEAHAWKS; break;
            case BTN_GRID_MINUS:
                if (g_gridSize > 3) {
                    g_gridSize--;
                    if (g_winLength > g_gridSize) g_winLength = g_gridSize;
                }
                break;
            case BTN_GRID_PLUS:
                if (g_gridSize < 5) g_gridSize++;
                break;
            case BTN_WIN_MINUS:
                if (g_winLength > 3) g_winLength--;
                break;
            case BTN_WIN_PLUS:
                if (g_winLength < g_gridSize) g_winLength++;
                break;
            case BTN_START: {
                ResetBoard();
                if (g_mode == MODE_AI) {
                    if (rand() % 2 == 0) { humanMark = 'X'; aiMark = 'O'; }
                    else                  { humanMark = 'O'; aiMark = 'X'; }
                    // If AI goes first (X always starts)
                    if (aiMark == 'X') {
                        aiThinking = true;
                        g_screen = SCREEN_GAME;
                        InvalidateRect(hwnd, nullptr, FALSE);
                        SetTimer(hwnd, TIMER_AI, 300, NULL);
                        return 0;
                    }
                }
                g_screen = SCREEN_GAME;
                break;
            }
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }

        if (g_screen == SCREEN_GAME) {
            if (aiThinking) return 0;
            if (gameOver) return 0;
            if (g_mode == MODE_AI && currentPlayer != humanMark) return 0;

            int cellSize = CellSize();
            int ox = BoardOX(), oy = BoardOY();
            int col = (mx - ox) / cellSize, row = (my - oy) / cellSize;
            if (mx < ox || my < oy || col < 0 || col >= g_gridSize || row < 0 || row >= g_gridSize) return 0;
            if (board[row][col]) return 0;

            board[row][col] = currentPlayer;
            winner = CheckWinner();
            if (winner || IsBoardFull()) {
                gameOver = true;
                g_screen = SCREEN_GAME_OVER;
                InvalidateRect(hwnd, nullptr, FALSE);
                return 0;
            }

            currentPlayer = (currentPlayer == 'X') ? 'O' : 'X';

            if (g_mode == MODE_AI) {
                aiThinking = true;
                SetTimer(hwnd, TIMER_AI, 300, NULL);
            }
            InvalidateRect(hwnd, nullptr, FALSE);
            return 0;
        }

        if (g_screen == SCREEN_GAME_OVER) {
            if (btn == BTN_PLAY_AGAIN) {
                ResetBoard();
                if (g_mode == MODE_AI) {
                    if (rand() % 2 == 0) { humanMark = 'X'; aiMark = 'O'; }
                    else                  { humanMark = 'O'; aiMark = 'X'; }
                    if (aiMark == 'X') {
                        aiThinking = true;
                        g_screen = SCREEN_GAME;
                        InvalidateRect(hwnd, nullptr, FALSE);
                        SetTimer(hwnd, TIMER_AI, 300, NULL);
                        return 0;
                    }
                }
                g_screen = SCREEN_GAME;
                InvalidateRect(hwnd, nullptr, FALSE);
            } else if (btn == BTN_MAIN_MENU) {
                g_screen = SCREEN_MENU;
                InvalidateRect(hwnd, nullptr, FALSE);
            }
            return 0;
        }
        return 0;
    }

    case WM_TIMER:
        if (wParam == TIMER_AI) {
            KillTimer(hwnd, TIMER_AI);
            DoAIMove(hwnd);
        }
        return 0;

    case WM_KEYDOWN:
        if (wParam == 'R' && g_screen == SCREEN_GAME) {
            ResetBoard();
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        if (wParam == VK_ESCAPE) {
            g_screen = SCREEN_MENU;
            KillTimer(hwnd, TIMER_AI);
            aiThinking = false;
            InvalidateRect(hwnd, nullptr, FALSE);
        }
        return 0;

    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}
