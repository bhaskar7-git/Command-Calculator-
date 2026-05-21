/*
 * ============================================================
 *   Feature Rich CLI Scientific Calculator in C
 * ============================================================
 */

#define _XOPEN_SOURCE 600

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <ctype.h>
#include <time.h>

/* ===== Fix for M_PI and M_E ===== */
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

#ifndef M_E
#define M_E 2.71828182845904523536
#endif

/* ===== Configuration ===== */
#define VERSION      "1.0.0"
#define HISTORY_FILE "calc_history.log"
#define MAX_INPUT    512
#define MAX_HISTORY  200
#define MAX_TOKLEN   64

/* ===== ANSI Colors ===== */
#define RST  "\033[0m"
#define BOLD "\033[1m"
#define DIM  "\033[2m"
#define RED  "\033[91m"
#define GRN  "\033[92m"
#define YEL  "\033[93m"
#define BLU  "\033[94m"
#define MAG  "\033[95m"
#define CYN  "\033[96m"
#define WHT  "\033[97m"

/* ===== Token Types ===== */
typedef enum {
    T_NUM,
    T_PLUS,
    T_MINUS,
    T_STAR,
    T_SLASH,
    T_PCT,
    T_CARET,
    T_LPAREN,
    T_RPAREN,
    T_FUNC,
    T_COMMA,
    T_EOF,
    T_ERR
} TType;

typedef struct {
    TType type;
    double num;
    char name[MAX_TOKLEN];
} Token;

/* ===== Global Variables ===== */
static int g_deg = 0;
static double g_ans = 0.0;
static double g_mem = 0.0;
static int g_session = 0;

static int g_err = 0;
static char g_errmsg[256];

typedef struct {
    char expr[MAX_INPUT];
    double result;
    char ts[32];
} HEntry;

static HEntry g_hist[MAX_HISTORY];
static int g_hcnt = 0;

/* ===== Lexer ===== */
typedef struct {
    const char *src;
    int pos;
    Token cur;
} Lexer;

/* ===== Error Handling ===== */
static void set_err(const char *m) {
    g_err = 1;

    strncpy(g_errmsg, m, sizeof(g_errmsg) - 1);

    g_errmsg[sizeof(g_errmsg) - 1] = '\0';
}

/* ===== Angle Conversion ===== */
static double to_rad(double x) {
    return g_deg ? x * M_PI / 180.0 : x;
}

static double from_rad(double x) {
    return g_deg ? x * 180.0 / M_PI : x;
}

/* ===== Factorial ===== */
static double fact(double n) {

    if (n < 0 || n != floor(n)) {
        set_err("Factorial requires non-negative integer");
        return 0;
    }

    if (n > 170) {
        set_err("Factorial overflow");
        return 0;
    }

    double r = 1.0;

    for (int i = 2; i <= (int)n; i++) {
        r *= i;
    }

    return r;
}

/* ===== Combination ===== */
static double nCr(double n, double r) {

    if (n < 0 || r < 0 || r > n) {
        set_err("Invalid nCr arguments");
        return 0;
    }

    return fact(n) / (fact(r) * fact(n - r));
}

/* ===== Skip Spaces ===== */
static void skip_ws(Lexer *L) {

    while (L->src[L->pos] == ' ' ||
           L->src[L->pos] == '\t') {

        L->pos++;
    }
}

/* ===== Identifier Lexer ===== */
static Token lex_ident(Lexer *L) {

    int s = L->pos;

    while (isalpha((unsigned char)L->src[L->pos]) ||
           isdigit((unsigned char)L->src[L->pos]) ||
           L->src[L->pos] == '_') {

        L->pos++;
    }

    int len = L->pos - s;

    Token t;

    t.num = 0;

    strncpy(t.name, L->src + s, len);

    t.name[len] = '\0';

    /* Constants */
    if (!strcmp(t.name, "pi")) {
        t.type = T_NUM;
        t.num = M_PI;
        return t;
    }

    if (!strcmp(t.name, "e")) {
        t.type = T_NUM;
        t.num = M_E;
        return t;
    }

    if (!strcmp(t.name, "ans")) {
        t.type = T_NUM;
        t.num = g_ans;
        return t;
    }

    if (!strcmp(t.name, "mem")) {
        t.type = T_NUM;
        t.num = g_mem;
        return t;
    }

    /* Functions */
    const char *fns[] = {
        "sin","cos","tan",
        "asin","acos","atan","atan2",
        "sqrt","cbrt",
        "ln","log","log2","log10",
        "exp","exp2",
        "abs","ceil","floor","round","trunc",
        "fact","sign","ncr",
        "deg","rad",
        NULL
    };

    for (int i = 0; fns[i]; i++) {

        if (!strcmp(t.name, fns[i])) {
            t.type = T_FUNC;
            return t;
        }
    }

    snprintf(g_errmsg,
             sizeof(g_errmsg),
             "Unknown identifier: %s",
             t.name);

    g_err = 1;

    t.type = T_ERR;

    return t;
}

/* ===== Get Next Token ===== */
static Token lex_next(Lexer *L) {

    skip_ws(L);

    char c = L->src[L->pos];

    Token t;

    t.num = 0;

    t.name[0] = '\0';

    if (!c || c == '\n') {
        t.type = T_EOF;
        return t;
    }

    if (isdigit((unsigned char)c) ||
       (c == '.' &&
        isdigit((unsigned char)L->src[L->pos + 1]))) {

        char *end;

        t.num = strtod(L->src + L->pos, &end);

        L->pos = (int)(end - L->src);

        t.type = T_NUM;

        return t;
    }

    if (isalpha((unsigned char)c)) {
        return lex_ident(L);
    }

    L->pos++;

    switch (c) {

        case '+':
            t.type = T_PLUS;
            return t;

        case '-':
            t.type = T_MINUS;
            return t;

        case '*':
            t.type = T_STAR;
            return t;

        case '/':
            t.type = T_SLASH;
            return t;

        case '%':
            t.type = T_PCT;
            return t;

        case '^':
            t.type = T_CARET;
            return t;

        case '(':
            t.type = T_LPAREN;
            return t;

        case ')':
            t.type = T_RPAREN;
            return t;

        case ',':
            t.type = T_COMMA;
            return t;

        default:

            snprintf(g_errmsg,
                     sizeof(g_errmsg),
                     "Unknown character: %c",
                     c);

            g_err = 1;

            t.type = T_ERR;

            return t;
    }
}

/* ===== Advance Token ===== */
static void adv(Lexer *L) {
    L->cur = lex_next(L);
}

/* ===== Parser ===== */
static double parse_expr(Lexer *L);

/* ===== Function Calls ===== */
static double call_func(const char *fn,
                        double a,
                        double b,
                        int two) {

    if (!strcmp(fn, "sin")) return sin(to_rad(a));

    if (!strcmp(fn, "cos")) return cos(to_rad(a));

    if (!strcmp(fn, "tan")) return tan(to_rad(a));

    if (!strcmp(fn, "asin")) return from_rad(asin(a));

    if (!strcmp(fn, "acos")) return from_rad(acos(a));

    if (!strcmp(fn, "atan")) return from_rad(atan(a));

    if (!strcmp(fn, "atan2")) {

        if (!two) {
            set_err("atan2(y,x) requires 2 args");
            return 0;
        }

        return from_rad(atan2(a, b));
    }

    if (!strcmp(fn, "sqrt")) {

        if (a < 0) {
            set_err("sqrt of negative");
            return 0;
        }

        return sqrt(a);
    }

    if (!strcmp(fn, "cbrt")) return cbrt(a);

    if (!strcmp(fn, "ln") || !strcmp(fn, "log")) {

        if (a <= 0) {
            set_err("log domain error");
            return 0;
        }

        return log(a);
    }

    if (!strcmp(fn, "log2")) return log2(a);

    if (!strcmp(fn, "log10")) return log10(a);

    if (!strcmp(fn, "exp")) return exp(a);

    if (!strcmp(fn, "exp2")) return exp2(a);

    if (!strcmp(fn, "abs")) return fabs(a);

    if (!strcmp(fn, "ceil")) return ceil(a);

    if (!strcmp(fn, "floor")) return floor(a);

    if (!strcmp(fn, "round")) return round(a);

    if (!strcmp(fn, "trunc")) return trunc(a);

    if (!strcmp(fn, "fact")) return fact(a);

    if (!strcmp(fn, "sign")) return (a > 0) - (a < 0);

    if (!strcmp(fn, "deg")) return a * 180.0 / M_PI;

    if (!strcmp(fn, "rad")) return a * M_PI / 180.0;

    if (!strcmp(fn, "ncr")) {

        if (!two) {
            set_err("ncr(n,r) requires 2 args");
            return 0;
        }

        return nCr(a, b);
    }

    set_err("Unknown function");

    return 0;
}

/* ===== Parse Primary ===== */
static double parse_primary(Lexer *L) {

    if (g_err)
        return 0;

    Token t = L->cur;

    if (t.type == T_NUM) {

        adv(L);

        return t.num;
    }

    if (t.type == T_LPAREN) {

        adv(L);

        double v = parse_expr(L);

        if (L->cur.type != T_RPAREN) {

            set_err("Missing )");

            return 0;
        }

        adv(L);

        return v;
    }

    if (t.type == T_FUNC) {

        char fn[MAX_TOKLEN];

        strncpy(fn, t.name, MAX_TOKLEN);

        adv(L);

        if (L->cur.type != T_LPAREN) {

            set_err("Expected (");

            return 0;
        }

        adv(L);

        double a = parse_expr(L);

        double b = 0;

        int two = 0;

        if (L->cur.type == T_COMMA) {

            adv(L);

            b = parse_expr(L);

            two = 1;
        }

        if (L->cur.type != T_RPAREN) {

            set_err("Expected )");

            return 0;
        }

        adv(L);

        return call_func(fn, a, b, two);
    }

    set_err("Unexpected token");

    return 0;
}

/* ===== Unary ===== */
static double parse_unary(Lexer *L) {

    if (L->cur.type == T_MINUS) {

        adv(L);

        return -parse_unary(L);
    }

    if (L->cur.type == T_PLUS) {

        adv(L);

        return parse_unary(L);
    }

    return parse_primary(L);
}

/* ===== Power ===== */
static double parse_power(Lexer *L) {

    double base = parse_unary(L);

    if (L->cur.type == T_CARET) {

        adv(L);

        double ex = parse_power(L);

        return pow(base, ex);
    }

    return base;
}

/* ===== Term ===== */
static double parse_term(Lexer *L) {

    double v = parse_power(L);

    while (L->cur.type == T_STAR ||
           L->cur.type == T_SLASH ||
           L->cur.type == T_PCT) {

        TType op = L->cur.type;

        adv(L);

        double r = parse_power(L);

        if (op == T_STAR)
            v *= r;

        else if (op == T_SLASH) {

            if (!r) {
                set_err("Division by zero");
                return 0;
            }

            v /= r;
        }

        else {

            if (!r) {
                set_err("Modulo by zero");
                return 0;
            }

            v = fmod(v, r);
        }
    }

    return v;
}

/* ===== Expression ===== */
static double parse_expr(Lexer *L) {

    double v = parse_term(L);

    while (L->cur.type == T_PLUS ||
           L->cur.type == T_MINUS) {

        TType op = L->cur.type;

        adv(L);

        double r = parse_term(L);

        if (op == T_PLUS)
            v += r;
        else
            v -= r;
    }

    return v;
}

/* ===== Evaluate ===== */
static double evaluate(const char *expr, int *ok) {

    g_err = 0;

    g_errmsg[0] = '\0';

    Lexer L;

    L.src = expr;

    L.pos = 0;

    adv(&L);

    double result = parse_expr(&L);

    if (!g_err && L.cur.type != T_EOF) {
        set_err("Unexpected token");
    }

    *ok = !g_err;

    return result;
}

/* ===== History ===== */
static void ts_now(char *buf, size_t n) {

    time_t t = time(NULL);

    strftime(buf,
             n,
             "%Y-%m-%d %H:%M:%S",
             localtime(&t));
}

static void hist_add(const char *e, double r) {

    if (g_hcnt >= MAX_HISTORY) {

        memmove(g_hist,
                g_hist + 1,
                (MAX_HISTORY - 1) * sizeof(HEntry));

        g_hcnt = MAX_HISTORY - 1;
    }

    strncpy(g_hist[g_hcnt].expr,
            e,
            MAX_INPUT - 1);

    g_hist[g_hcnt].result = r;

    ts_now(g_hist[g_hcnt].ts, 32);

    g_hcnt++;
}

/* ===== UI ===== */
static void banner(void) {

    printf(CYN BOLD);

    printf("\n====================================\n");

    printf(" CLI Scientific Calculator v%s\n",
           VERSION);

    printf("====================================\n");

    printf(RST);
}

static void prompt(void) {

    printf(BOLD GRN
           "[%s] [mem=%.4g] > "
           RST,

           g_deg ? "DEG" : "RAD",
           g_mem);

    fflush(stdout);
}

static char *trim(char *s) {

    while (isspace((unsigned char)*s))
        s++;

    if (*s == '\0')
        return s;

    char *e = s + strlen(s) - 1;

    while (e > s &&
           isspace((unsigned char)*e)) {

        *e-- = '\0';
    }

    return s;
}

/* ===== Commands ===== */
static int handle_cmd(char *s) {

    if (!strcmp(s, "exit") ||
        !strcmp(s, "quit")) {

        return -1;
    }

    if (!strcmp(s, "deg")) {

        g_deg = 1;

        printf("Degree mode ON\n");

        return 1;
    }

    if (!strcmp(s, "rad")) {

        g_deg = 0;

        printf("Radian mode ON\n");

        return 1;
    }

    if (!strcmp(s, "ms")) {

        g_mem = g_ans;

        printf("Memory stored\n");

        return 1;
    }

    if (!strcmp(s, "mr")) {

        printf("Memory = %.10g\n", g_mem);

        return 1;
    }

    if (!strcmp(s, "m+")) {

        g_mem += g_ans;

        printf("Memory updated\n");

        return 1;
    }

    if (!strcmp(s, "mc")) {

        g_mem = 0;

        printf("Memory cleared\n");

        return 1;
    }

    return 0;
}

/* ===== Main ===== */
int main(void) {

    char line[MAX_INPUT];

    banner();

    while (1) {

        prompt();

        if (!fgets(line,
                   sizeof(line),
                   stdin)) {

            printf("\n");

            break;
        }

        line[strcspn(line, "\n")] = '\0';

        char *s = trim(line);

        if (!*s)
            continue;

        int cmd = handle_cmd(s);

        if (cmd == -1)
            break;

        if (cmd == 1)
            continue;

        int ok;

        double result = evaluate(s, &ok);

        if (ok) {

            g_ans = result;

            g_session++;

            hist_add(s, result);

            printf(GRN BOLD
                   "= %.10g\n\n"
                   RST,

                   result);
        }

        else {

            printf(RED BOLD
                   "Error: %s\n\n"
                   RST,

                   g_errmsg);
        }
    }

    printf(CYN
           "\nGoodbye! %d expressions evaluated.\n"
           RST,

           g_session);

    return 0;
}
