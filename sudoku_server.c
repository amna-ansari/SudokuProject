/* MAIN FILE: a small web server that connects the browser to the C game logic */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <winsock2.h>
#include "sudoku.h"

/* Port number and the largest request we read */
#define PORT 8080
#define BUF_SIZE 16384

/* The one game currently being played */
static SudokuGame game;

/* write_grid_json: turns a 9x9 array into JSON text so JavaScript can read it */
static void write_grid_json(char *out, size_t cap, const int g[9][9]) {
    size_t pos = 0;
    int r, c;
    pos += snprintf(out + pos, cap - pos, "[");
    for (r = 0; r < 9; r++) {
        pos += snprintf(out + pos, cap - pos, "[");
        for (c = 0; c < 9; c++) {
            pos += snprintf(out + pos, cap - pos, "%d%s", g[r][c], (c < 8) ? "," : "");
        }
        pos += snprintf(out + pos, cap - pos, "]%s", (r < 8) ? "," : "");
    }
    snprintf(out + pos, cap - pos, "]");
}

/* send_response: sends an HTTP header and then the content to the browser */
static void send_response(SOCKET client, const char *status, const char *content_type, const char *body, size_t body_len) {
    char header[512];
    int hlen = snprintf(
        header, sizeof(header),
        "HTTP/1.1 %s\r\n"
        "Content-Type: %s\r\n"
        "Content-Length: %lu\r\n"
        "Cache-Control: no-store\r\n"
        "Connection: close\r\n\r\n",
        status, content_type, (unsigned long)body_len
    );
    send(client, header, hlen, 0);
    size_t sent = 0;
    while (sent < body_len) {
        int n = send(client, body + sent, (int)(body_len - sent), 0);
        if (n <= 0) break;
        sent += (size_t)n;
    }
}

/* send_file: reads index.html, style.css or script.js and sends it (404 if missing) */
static void send_file(SOCKET client, const char *path, const char *mime) {
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        const char *msg = "File not found";
        send_response(client, "404 Not Found", "text/plain", msg, strlen(msg));
        return;
    }
    fseek(fp, 0, SEEK_END);
    long sz = ftell(fp);
    rewind(fp);
    char *buf = (char *)malloc((size_t)sz + 1);
    if (!buf) {
        fclose(fp);
        return;
    }
    size_t read_n = fread(buf, 1, (size_t)sz, fp);
    fclose(fp);
    send_response(client, "200 OK", mime, buf, read_n);
    free(buf);
}

/* get_query_int: reads a number from the address, e.g. r=2 gives 2 */
static int get_query_int(const char *query, const char *key, int def_val) {
    char pattern[64];
    snprintf(pattern, sizeof(pattern), "%s=", key);
    const char *p = strstr(query, pattern);
    if (!p) return def_val;
    return atoi(p + strlen(pattern));
}

/* send_game_json: sends board, fixed cells, conflicts, solved, undo state and hint */
static void send_game_json(SOCKET client, int hint_r, int hint_c, int hint_v) {
    char board_j[512], fixed_j[512], conflict_j[512], body[2400];
    write_grid_json(board_j, sizeof(board_j), game.board);
    write_grid_json(fixed_j, sizeof(fixed_j), game.fixed);
    write_grid_json(conflict_j, sizeof(conflict_j), game.conflict);

    int len = snprintf(
        body, sizeof(body),
        "{\"board\":%s,\"fixed\":%s,\"conflict\":%s,\"solved\":%s,"
        "\"canUndo\":%s,\"hint\":{\"r\":%d,\"c\":%d,\"v\":%d}}",
        board_j, fixed_j, conflict_j,
        game.solved ? "true" : "false",
        game.history_top > 0 ? "true" : "false",
        hint_r, hint_c, hint_v
    );
    send_response(client, "200 OK", "application/json", body, (size_t)len);
}

/* go_to_exe_folder: switches to the folder that contains the program */
/* So index.html etc. are found no matter where the program is started from */
static void go_to_exe_folder(void) {
    char path[MAX_PATH];
    char *slash;
    DWORD n = GetModuleFileNameA(NULL, path, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return;
    slash = strrchr(path, '\\');
    if (slash) {
        *slash = '\0';
        SetCurrentDirectoryA(path);
    }
}

/* main: starts the server, opens the browser and answers requests */
int main(void) {
    /* Start Windows networking (Winsock) */
    WSADATA wsa;
    if (WSAStartup(MAKEWORD(2, 2), &wsa) != 0) {
        printf("WSAStartup failed.\n");
        return 1;
    }

    /* Find the web files and make the first puzzle */
    go_to_exe_folder();
    generate_puzzle(&game, "medium");

    /* Create a TCP socket */
    SOCKET server = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (server == INVALID_SOCKET) {
        printf("Socket creation failed.\n");
        WSACleanup();
        return 1;
    }

    /* Use this computer only (127.0.0.1), port 8080 */
    struct sockaddr_in addr;
    memset(&addr, 0, sizeof(addr));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    addr.sin_port = htons(PORT);

    /* Claim the port and start listening; stop if the port is busy */
    if (bind(server, (struct sockaddr *)&addr, sizeof(addr)) == SOCKET_ERROR ||
        listen(server, 16) == SOCKET_ERROR) {
        printf("Port %d is busy. Close the other Sudoku window and run again.\n", PORT);
        system("pause");
        closesocket(server);
        WSACleanup();
        return 1;
    }

    /* Show the address and open it in the default browser */
    printf("Sudoku server running at http://127.0.0.1:%d/\n", PORT);
    printf("Keep this window open while playing.\n");
    system("start http://127.0.0.1:8080/");

    /* Keep answering requests until the window is closed */
    while (1) {
        /* Wait for the browser to connect */
        SOCKET client = accept(server, NULL, NULL);
        if (client == INVALID_SOCKET) continue;

        /* browsers open spare connections; don't wait on them forever */
        DWORD timeout_ms = 500;
        setsockopt(client, SOL_SOCKET, SO_RCVTIMEO, (const char *)&timeout_ms, sizeof(timeout_ms));

        /* Read the request text */
        char req[BUF_SIZE];
        int n = recv(client, req, BUF_SIZE - 1, 0);
        if (n > 0) {
            req[n] = '\0';
            /* Get the method (GET) and the path */
            char method[16] = {0}, target[512] = {0};
            sscanf(req, "%15s %511s", method, target);

            /* Separate the path from the values after ? */
            char *qmark = strchr(target, '?');
            const char *query = "";
            if (qmark) {
                *qmark = '\0';
                query = qmark + 1;
            }

            /* Choose what to do according to the path */
            if (strcmp(target, "/") == 0) {
                send_file(client, "index.html", "text/html; charset=utf-8");
            } else if (strcmp(target, "/style.css") == 0) {
                send_file(client, "style.css", "text/css; charset=utf-8");
            } else if (strcmp(target, "/script.js") == 0) {
                send_file(client, "script.js", "application/javascript; charset=utf-8");
            /* Send the current game */
            } else if (strcmp(target, "/api/state") == 0) {
                send_game_json(client, -1, -1, 0);
            /* New puzzle with the chosen difficulty */
            } else if (strcmp(target, "/api/new") == 0) {
                char level[16] = "medium";
                const char *lp = strstr(query, "level=");
                if (lp) sscanf(lp + 6, "%15[^&]", level);
                generate_puzzle(&game, level);
                send_game_json(client, -1, -1, 0);
            /* Place the number v at row r, column c */
            } else if (strcmp(target, "/api/move") == 0) {
                int r = get_query_int(query, "r", -1);
                int c = get_query_int(query, "c", -1);
                int v = get_query_int(query, "v", 0);
                sudoku_set_cell(&game, r, c, v);
                send_game_json(client, -1, -1, 0);
            /* Empty a cell */
            } else if (strcmp(target, "/api/erase") == 0) {
                int r = get_query_int(query, "r", -1);
                int c = get_query_int(query, "c", -1);
                sudoku_erase_cell(&game, r, c);
                send_game_json(client, -1, -1, 0);
            /* Take back the last move */
            } else if (strcmp(target, "/api/undo") == 0) {
                sudoku_undo(&game);
                send_game_json(client, -1, -1, 0);
            /* Fill one correct number */
            } else if (strcmp(target, "/api/hint") == 0) {
                int hr = -1, hc = -1, hv = 0;
                sudoku_hint(&game, &hr, &hc, &hv);
                send_game_json(client, hr, hc, hv);
            /* Restart the same puzzle */
            } else if (strcmp(target, "/api/restart") == 0) {
                sudoku_restart(&game);
                send_game_json(client, -1, -1, 0);
            } else {
                /* Unknown address */
                const char *msg = "Not found";
                send_response(client, "404 Not Found", "text/plain", msg, strlen(msg));
            }
        }
        /* Finish this request */
        closesocket(client);
    }

    /* Close networking */
    closesocket(server);
    WSACleanup();
    return 0;
}
