#ifndef SUDOKU_H        /* if this header is not yet included */
#define SUDOKU_H        /* mark it as included */

#define MAX_HISTORY 400 /* most moves that undo can remember */

/* One move, saved so it can be undone */
typedef struct {
    int row, col, prev_val;  /* cell position and its old value */
} Move;

/* Everything about the current game */
typedef struct {
    int board[9][9];            /* numbers on screen, 0 = empty */
    int fixed[9][9];            /* 1 = given clue, cannot change */
    int solution[9][9];         /* the correct answer */
    int conflict[9][9];         /* 1 = clashing number, shown red */
    Move history[MAX_HISTORY];  /* stack of moves for undo */
    int history_top;            /* number of moves saved */
    int solved;                 /* 1 = puzzle completed */
} SudokuGame;

/* Makes a new puzzle: "easy", "medium" or "hard" */
void generate_puzzle(SudokuGame *game, const char *level);

/* Returns 1 if val does not clash in its row, column or 3x3 box */
int  is_valid_move(int grid[9][9], int row, int col, int val);

/* Fills the empty cells using backtracking, returns 1 if solved */
int  sudoku_solve(int grid[9][9]);

/* Puts the player's number in a cell, returns 1 if changed */
int  sudoku_set_cell(SudokuGame *game, int row, int col, int val);

/* Empties a cell, returns 1 if erased */
int  sudoku_erase_cell(SudokuGame *game, int row, int col);

/* Takes back the last move, returns 0 if there is none */
int  sudoku_undo(SudokuGame *game);

/* Fills one empty or wrong cell and reports which one */
int  sudoku_hint(SudokuGame *game, int *row, int *col, int *val);

/* Clears the player's numbers and starts the same puzzle again */
void sudoku_restart(SudokuGame *game);

#endif                  /* end of the include guard */
