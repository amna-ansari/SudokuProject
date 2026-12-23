#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "sudoku.h"

/* 1 if val does not already appear in the row, column or 3x3 box */
int is_valid_move(int grid[9][9], int row, int col, int val) {
    int i, r, c;                              /* loop counters */
    if (val < 1 || val > 9) return 0;         /* only 1-9 allowed */
    for (i = 0; i < 9; i++) {                 /* check 9 positions */
        if (i != col && grid[row][i] == val) return 0;   /* found in row */
        if (i != row && grid[i][col] == val) return 0;   /* found in column */
    }
    for (r = row / 3 * 3; r < row / 3 * 3 + 3; r++)      /* 3 rows of the box */
        for (c = col / 3 * 3; c < col / 3 * 3 + 3; c++)  /* 3 columns of the box */
            if ((r != row || c != col) && grid[r][c] == val) return 0;
    return 1;                                 /* no clash */
}

/* Finds the empty cell with the fewest choices (makes backtracking fast).
   Returns 0 when the grid is full. */
static int find_best_cell(int grid[9][9], int *row, int *col) {
    int r, c, v, n, best = 10;
    for (r = 0; r < 9; r++) {
        for (c = 0; c < 9; c++) {
            if (grid[r][c] != 0) continue;
            n = 0;
            for (v = 1; v <= 9; v++) n += is_valid_move(grid, r, c, v);
            if (n < best) { best = n; *row = r; *col = c; }
        }
    }
    return best < 10;
}

static void shuffle(int *a, int n) {
    int i, j, t;
    for (i = n - 1; i > 0; i--) {
        j = rand() % (i + 1);
        t = a[i]; a[i] = a[j]; a[j] = t;
    }
}

/* Backtracking. random != 0 tries digits in random order. */
static int backtrack(int grid[9][9], int random) {
    int r = 0, c = 0, i;                      /* chosen cell and counter */
    int nums[9] = {1, 2, 3, 4, 5, 6, 7, 8, 9};   /* digits to try */
    if (!find_best_cell(grid, &r, &c)) return 1; /* no empty cell: solved */
    if (random) shuffle(nums, 9);             /* mix digits for new puzzles */
    for (i = 0; i < 9; i++) {                 /* try each digit */
        if (!is_valid_move(grid, r, c, nums[i])) continue;  /* skip clashes */
        grid[r][c] = nums[i];                 /* place it */
        if (backtrack(grid, random)) return 1;   /* solve the rest */
        grid[r][c] = 0;                       /* failed: remove it */
    }
    return 0;                                 /* nothing fits: go back */
}
int sudoku_solve(int grid[9][9]) {
    return backtrack(grid, 0);
}

/* Counts solutions, stopping at 2. The grid is left unchanged. */
static int count_solutions(int grid[9][9]) {
    int r = 0, c = 0, v, total = 0;
    if (!find_best_cell(grid, &r, &c)) return 1;
    for (v = 1; v <= 9 && total < 2; v++) {
        if (!is_valid_move(grid, r, c, v)) continue;
        grid[r][c] = v;
        total += count_solutions(grid);
        grid[r][c] = 0;
    }
    return total;
}

static void update_status(SudokuGame *game) {
    int r, c, v;
    game->solved = 1;
    for (r = 0; r < 9; r++) {
        for (c = 0; c < 9; c++) {
            v = game->board[r][c];
            game->conflict[r][c] = v != 0 && !is_valid_move(game->board, r, c, v);
            if (v == 0 || game->conflict[r][c]) game->solved = 0;
        }
    }
}

void generate_puzzle(SudokuGame *game, const char *level) {
    static int seeded = 0;          /* keeps its value between calls */
    int order[81], i, r, c, backup, removed = 0, target = 42;  /* 42 = medium */

    if (!seeded) { srand((unsigned int)time(NULL)); seeded = 1; }  /* seed once */
    if (strcmp(level, "easy") == 0) target = 32;       /* fewer blanks */
    else if (strcmp(level, "hard") == 0) target = 52;  /* more blanks */

    memset(game, 0, sizeof(*game));             /* clear the whole game */
    backtrack(game->board, 1);                  /* fill a random full grid */
    memcpy(game->solution, game->board, sizeof(game->board));  /* save answer */

    for (i = 0; i < 81; i++) order[i] = i;      /* list all positions */
    shuffle(order, 81);                         /* random removal order */
    for (i = 0; i < 81 && removed < target; i++) {
        r = order[i] / 9;                       /* position to row */
        c = order[i] % 9;                       /* position to column */
        backup = game->board[r][c];             /* remember number */
        game->board[r][c] = 0;                  /* remove it */
        if (count_solutions(game->board) == 1) removed++;  /* still unique */
        else game->board[r][c] = backup;        /* put it back */
    }

    for (r = 0; r < 9; r++)
        for (c = 0; c < 9; c++)
            game->fixed[r][c] = game->board[r][c] != 0;  /* clues are locked */
    update_status(game);                        /* set conflicts and solved */
}

/* Writes a value (0 = empty) and remembers the old one for undo */
static int change_cell(SudokuGame *game, int row, int col, int val) {
    Move m;                                     /* record for undo */
    if (row < 0 || row > 8 || col < 0 || col > 8) return 0;  /* off board */
    if (game->fixed[row][col] || game->board[row][col] == val) return 0;

    if (game->history_top == MAX_HISTORY) {     /* stack is full */
        memmove(game->history, game->history + 1,
                (MAX_HISTORY - 1) * sizeof(Move));  /* drop the oldest */
        game->history_top--;
    }
    m.row = row;                                /* save the position */
    m.col = col;
    m.prev_val = game->board[row][col];         /* save the old value */
    game->history[game->history_top++] = m;     /* push on stack */
    game->board[row][col] = val;                /* write the new value */
    update_status(game);                        /* recheck board */
    return 1;
}

int sudoku_set_cell(SudokuGame *game, int row, int col, int val) {
    if (val < 1 || val > 9) return 0;           /* reject bad numbers */
    return change_cell(game, row, col, val);    /* write it */
}

int sudoku_erase_cell(SudokuGame *game, int row, int col) {
    return change_cell(game, row, col, 0);      /* 0 means empty */
}

int sudoku_undo(SudokuGame *game) {
    Move m;
    if (game->history_top == 0) return 0;       /* nothing to undo */
    m = game->history[--game->history_top];     /* pop the last move */
    game->board[m.row][m.col] = m.prev_val;     /* restore old value */
    update_status(game);
    return 1;
}
/* Solves the original puzzle, then fills one empty or wrong cell */
int sudoku_hint(SudokuGame *game, int *row, int *col, int *val) {
    int grid[9][9], cells[81], r, c, n = 0, pick;
    for (r = 0; r < 9; r++)
        for (c = 0; c < 9; c++)                 /* copy only the clues */
            grid[r][c] = game->fixed[r][c] ? game->board[r][c] : 0;
    if (!sudoku_solve(grid)) return 0;          /* solve the copy */

    for (r = 0; r < 9; r++)
        for (c = 0; c < 9; c++)                 /* list empty or wrong cells */
            if (game->board[r][c] != grid[r][c]) cells[n++] = r * 9 + c;
    if (n == 0) return 0;                       /* nothing left */

    pick = cells[rand() % n];                   /* choose one at random */
    *row = pick / 9;                            /* send results back */
    *col = pick % 9;                            /* through pointers */
    *val = grid[*row][*col];
    return change_cell(game, *row, *col, *val); /* fill it */
}

void sudoku_restart(SudokuGame *game) {
    int r, c;
    for (r = 0; r < 9; r++)
        for (c = 0; c < 9; c++)
            if (!game->fixed[r][c]) game->board[r][c] = 0;  /* clear your entries */
    game->history_top = 0;                      /* empty the undo stack */
    update_status(game);
}
