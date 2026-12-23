/* Ledger's sheet (apps/ledger/sheet.h): by hand here, and by the thousand
 * against Python's decimal module in test_ledger.py, which talks to
 * "test_ledger serve" a line at a time. */
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define MAX(a, b) ((a) > (b) ? (a) : (b))
#include "apps/ledger/sheet.h"

static int checks, bad;
#define CHECK(c, ...) do { checks++; if (!(c)) { bad++; printf("FAIL %s:%d ", #c, __LINE__); printf(__VA_ARGS__); puts(""); } } while (0)

static void put(const char *at, const char *s)
{
    struct tl_ref f;
    if (!tl_ref(at, &f) || f.r >= TL_ROWS)
        abort();
    tl_type(f.c, f.r, s);
}
static const char *get(const char *at)
{
    static char t[4][TL_TEXT];
    static int k;
    struct tl_ref f;
    if (!tl_ref(at, &f) || f.r >= TL_ROWS)
        abort();
    k = (k + 1) % 4;
    tl_shown(f.c, f.r, t[k], TL_TEXT);
    return t[k];
}
static void is(const char *formula, const char *want)
{
    put("Z500", formula);
    tl_recalc();
    CHECK(!strcmp(get("Z500"), want), "%s gave %s, not %s", formula, get("Z500"), want);
    tl_cell[TL_AT(25, 499)] = (struct tl_cell){ 0 };
}

static int serve(void)
{
    static char l[400000];
    while (fgets(l, sizeof l, stdin)) {
        l[strcspn(l, "\n")] = 0;
        char *a = l + 2, *b = strchr(a, ' ');
        if (b)
            *b++ = 0;
        if (l[0] == 'p')
            put(a, b ? b : "");
        else if (l[0] == 'c')
            tl_clear();
        else if (l[0] == 'r')
            tl_recalc();
        else if (l[0] == 'g')
            puts(get(a));
        else if (l[0] == 'i' || l[0] == 'j')
            puts(tl_insert(l[0] == 'j', atoi(a), atoi(b)) ? "ok" : "no");
        else if (l[0] == 't')
            puts(tl_cell[TL_AT(a[0] - 'A', atoi(a + 1) - 1)].text);
        fflush(stdout);
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 1 && !strcmp(argv[1], "serve"))
        return serve();
    static char a[4 << 20], b[4 << 20];
    for (int i = 1; i < argc; i++) {    /* the card's sheets: they open, and nothing in them is wrong */
        FILE *f = fopen(argv[i], "rb");
        int len = f ? (int)fread(a, 1, sizeof a, f) : 0, full = 0;
        if (f)
            fclose(f);
        if (strstr(argv[i], ".csv"))
            tl_clear();
        CHECK(strstr(argv[i], ".csv") ? !tl_read_table(a, len, 0, 0) : tl_unpack(a, len) && tl_pack(b, sizeof b) > 0, "%s", argv[i]);
        tl_recalc();
        for (int k = 0; k < TL_CELLS; k++) {
            full += tl_cell[k].kind != TV_NONE;
            CHECK(tl_cell[k].kind != TV_ERR, "%s: %s", argv[i], tl_cell[k].text);
        }
        CHECK(full > 30, "%s: %d cells", argv[i], full);
    }
    tl_clear();
    int64_t n;
    int look;
    CHECK(tl_number("1,234.50", &n, &look) && n == 1234500000 && !look, "commas");
    CHECK(tl_number(" -\xa3" "12 ", &n, &look) && n == -12000000 && look == TF_POUND, "pounds");
    CHECK(tl_number("$-12", &n, &look) && n == -12000000 && look == TF_DOLLAR, "dollars");
    CHECK(tl_number("(5)", &n, &look) && n == -5000000, "a debt in brackets");
    CHECK(tl_number("12.5%", &n, &look) && n == 125000 && look == TF_PERCENT, "per cent");
    CHECK(tl_number(".1234565", &n, &look) && n == 123457, "rounded in");
    CHECK(tl_number("9223372036854.775807", &n, &look) && n == INT64_MAX, "the largest");
    CHECK(!tl_number("9223372036854.775808", &n, &look) && !tl_number("99999999999999999999", &n, &look), "too large");
    static const char *const words[] = { "", " ", "-", "1,23", "1,2345", "1.2.3", "12a", "1 2", "%", "(5", "5)", ".", ",123", "1,,234", "\xa3", "--5a" };
    for (unsigned i = 0; i < sizeof words / sizeof *words; i++)
        CHECK(!tl_number(words[i], &n, &look), "\"%s\" is no number", words[i]);

    put("A1", "10"), put("A2", "20"), put("A3", "30.5"), put("B1", "apples"), put("B2", "Pears"), put("B3", "apples"), put("C1", "=A1*2");
    is("=0.1+0.2", "0.3"), is("=1+2*3", "7"), is("=(1+2)*3", "9"), is("=-2^2", "-4"), is("=2^-2", "0.25"), is("=2^3^2", "512"), is("=9^0.5", "3");
    is("=2^3*2", "16"), is("=10/4", "2.5"), is("=1/3", "0.333333"), is("=2/3", "0.666667"), is("=-2/3", "-0.666667"), is("=1/0", "#DIV/0!"), is("=0^-1", "#DIV/0!");
    is("=50%", "0.5"), is("=200*17.5%", "35"), is("=a1 + $A$2", "30"), is("=SUM(A1:A3)", "60.5"), is("=sum(a1:a3, 5, C1)", "85.5"), is("=SUM(A1:B3)", "60.5");
    is("=AVERAGE(A1:A3)", "20.166667"), is("=MIN(A1:A3)", "10"), is("=MAX(A1:A3)", "30.5"), is("=COUNT(A1:C9)", "4"), is("=MEDIAN(A1:A3)", "20");
    is("=MEDIAN(1,2,3,MEDIAN(10,20))", "2.5"), is("=AVERAGE(D1:D9)", "#DIV/0!"), is("=MIN(D1:D9)", "0");
    is("=IF(A1>5,\"big\",\"small\")", "big"), is("=IF(A1<5,1/0,7)", "7"), is("=IF(A1<5,1)", "FALSE"), is("=IF(1/0,1,2)", "#DIV/0!"), is("=IFERROR(1/0,\"oh\")", "oh");
    is("=AND(1,A1=10)", "TRUE"), is("=OR(0,FALSE)", "FALSE"), is("=NOT(A1=10)", "FALSE"), is("=1<>2", "TRUE"), is("=2>=2", "TRUE"), is("=\"abc\"=\"ABC\"", "TRUE");
    is("=ROUND(2.345,2)", "2.35"), is("=ROUND(-2.5)", "-3"), is("=ROUND(1234,-2)", "1200"), is("=INT(-1.5)", "-2"), is("=INT(1.5)", "1"), is("=INT(-3)", "-3");
    is("=MOD(7,3)", "1"), is("=MOD(-7,3)", "2"), is("=MOD(1,0)", "#DIV/0!"), is("=ABS(-4)", "4"), is("=SQRT(2)", "1.414214"), is("=SQRT(-1)", "#NUM!"), is("=PI()", "3.141593");
    is("=SUMIF(B1:B3,\"apples\",A1:A3)", "40.5"), is("=SUMIF(A1:A3,\">15\")", "50.5"), is("=COUNTIF(A1:A3,\"<>20\")", "2"), is("=COUNTIF(B1:B9,\"APPLES\")", "2");
    is("=COUNTIF(A1:A3,20)", "1"), is("=LOOKUP(\"pears\",B1:B3,A1:A3)", "20"), is("=LOOKUP(\"figs\",B1:B3,A1:A3)", "#N/A");
    is("=\"Total: \"&A1&\"!\"", "Total: 10!"), is("=\"say \"\"hi\"\"\"", "say \"hi\""), is("=LEN(B1)", "6"), is("=UPPER(B1)&LOWER(B2)", "APPLESpears"), is("=LEFT(B1,3)&RIGHT(B1,2)", "appes");
    is("=B1+1", "#VALUE!"), is("=\"5\"+1", "6"), is("=D1+1", "1"), is("=D1", "0"), is("=NOPE(1)", "#NAME?"), is("=nope", "#NAME?"), is("=A1:A3", "#VALUE!"), is("=A501", "#REF!");
    is("=", "#ERROR!"), is("=1+", "#ERROR!"), is("=(1", "#ERROR!"), is("=1)", "#ERROR!"), is("=1 2", "#ERROR!"), is("=\"open", "#ERROR!"), is("=SUM(", "#ERROR!"), is("=#REF!+1", "#REF!"), is("=#", "#ERROR!");
    is("=9000000000000*2", "#NUM!"), is("=9000000000000+9000000000000", "#NUM!"), is("=10^13", "#NUM!"), is("=2^0.3", "#NUM!");
    is("=((((((((((((((((((((((((((((((((((((((((((((((((((1))))))))))))))))))))))))))))))))))))))))))))))))))", "#ERROR!");
    is("'=1+1", "=1+1"), is("'5", "5"), is("=Z500", "#LOOP!"), is("=SUM(Z1:Z500)", "#LOOP!");

    /* looks */
    char t[TL_RES];
    static const struct { int64_t n; int look; const char *s; } shows[] = {
        { 1234567500000, TF_TWO, "1,234,567.50" }, { -999995000, TF_POUND, "-\xa3" "1,000.00" }, { 125000, TF_PERCENT, "12.5%" }, { 1000000, TF_PERCENT, "100%" },
        { -400000, TF_WHOLE, "0" }, { 999500000, TF_WHOLE, "1,000" }, { 0, TF_EURO, "\xdb" "0.00" }, { INT64_MAX, TF_PLAIN, "9223372036854.775807" }, { -INT64_MAX, TF_TWO, "-9,223,372,036,854.78" }, { 100, TF_PLAIN, "0.0001" } };
    for (unsigned i = 0; i < sizeof shows / sizeof *shows; i++) {
        tl_show_number(shows[i].n, shows[i].look, t);
        CHECK(!strcmp(t, shows[i].s), "shown as %s, not %s", t, shows[i].s);
    }

    /* long chains both ways, and big loops, with no stack to speak of */
    tl_clear();
    for (int i = 1; i < TL_CELLS; i++) {
        tl_name(t, (i - 1) % TL_COLS, (i - 1) / TL_COLS);
        snprintf(tl_cell[i].text, TL_TEXT, "=%s+1", t);
    }
    put("A1", "1"), tl_recalc();
    CHECK(!strcmp(get("Z500"), "13000"), "a chain forward: %s", get("Z500"));
    tl_clear();
    for (int i = 0; i < TL_CELLS - 1; i++) {
        tl_name(t, (i + 1) % TL_COLS, (i + 1) / TL_COLS);
        snprintf(tl_cell[i].text, TL_TEXT, "=%s+1", t);
    }
    put("Z500", "1"), tl_recalc();
    CHECK(!strcmp(get("A1"), "13000"), "a chain backward: %s", get("A1"));
    put("Z500", "=A1"), tl_recalc();
    CHECK(!strcmp(get("A1"), "#LOOP!") && !strcmp(get("M250"), "#LOOP!"), "a loop of them all: %s", get("A1"));
    tl_clear();                         /* every cell the sum of all the rows above it: many waiting at once */
    for (int r = 0; r < 120; r++)
        for (int c = 0; c < TL_COLS; c++) {
            tl_name(t, 25, 120 - r - 1);
            snprintf(tl_cell[TL_AT(c, 120 - r)].text, TL_TEXT, "=SUM(A1:%s)*0+1", t);
        }
    put("A1", "1"), tl_recalc();
    CHECK(!strcmp(get("C121"), "1"), "sums of sums: %s", get("C121"));

    /* formulas moved */
    static const struct { const char *s; int how, a, b; const char *want; } moves[] = {
        { "=A1+$B$2+$C3+D$4", TS_MOVE, 1, 2, "=B3+$B$2+$C5+E$4" }, { "=A1", TS_MOVE, -1, 0, "=#REF!" }, { "=\"A1\"&A1", TS_MOVE, 1, 0, "=\"A1\"&B1" }, { "A1", TS_MOVE, 1, 1, "A1" },
        { "=SUM(A1:A9)+LOG10(A1)", TS_MOVE, 0, 1, "=SUM(A2:A10)+LOG10(A2)" }, { "=A5+A6+$A$7", TS_ROWS, 5, 1, "=A5+A7+$A$8" }, { "=A5+A6+A7", TS_ROWS, 5, -1, "=A5+#REF!+A6" },
        { "=SUM(A1:A9)", TS_ROWS, 8, -1, "=SUM(A1:A8)" }, { "=SUM(A3:A9)", TS_ROWS, 0, -4, "=SUM(A1:A5)" }, { "=SUM(A3:A4)+1", TS_ROWS, 1, -5, "=SUM(#REF!)+1" }, { "=SUM(A1:C1)", TS_COLS, 1, 2, "=SUM(A1:E1)" },
        { "=SUM(A1:C1)", TS_COLS, 2, -1, "=SUM(A1:B1)" }, { "=A500", TS_ROWS, 0, 1, "=#REF!" } };
    for (unsigned i = 0; i < sizeof moves / sizeof *moves; i++) {
        tl_shift(moves[i].s, a, moves[i].how, moves[i].a, moves[i].b);
        CHECK(!strcmp(a, moves[i].want), "%s became %s, not %s", moves[i].s, a, moves[i].want);
    }

    /* rows in and out, sorting, filling, undo */
    tl_clear(), tl_now = 0, tl_keep();
    put("A1", "Name"), put("B1", "Cost"), put("A2", "tea"), put("B2", "2.50"), put("A3", "cake"), put("B3", "3"), put("A4", "Jam"), put("B4", "1"), put("C2", "=B2*2"), put("C3", "=B3*2"), put("C4", "=B4*2"), put("B5", "=SUM(B2:B4)");
    tl_chart = (struct tl_chart){ 1, 0, 0, 1, 3 };
    tl_keep(), tl_recalc();
    CHECK(tl_sort(0, 1, 2, 3, 0, false), "sorted"); tl_recalc(), tl_keep();
    CHECK(!strcmp(get("A2"), "cake") && !strcmp(get("C2"), "6") && !strcmp(get("A4"), "tea") && !strcmp(get("C4"), "5") && !strcmp(get("B5"), "6.5"), "sorted: %s %s %s", get("A2"), get("C2"), get("C4"));
    CHECK(tl_insert(false, 2, 1), "a row"); tl_recalc(), tl_keep();
    CHECK(!strcmp(get("B6"), "6.5") && !strcmp(get("C5"), "5") && tl_chart.r1 == 4, "a row in: %s %s", get("B6"), get("C5"));
    CHECK(tl_undo(-1) && tl_undo(-1), "undo"); tl_recalc();
    CHECK(!strcmp(get("A2"), "tea") && !strcmp(get("B5"), "6.5") && !tl_cell[TL_AT(1, 5)].text[0] && tl_chart.r1 == 3, "undone: %s", get("A2"));
    CHECK(tl_undo(1) && tl_undo(1) && !tl_undo(1), "redo"); tl_recalc();
    CHECK(!strcmp(get("C5"), "5"), "done again");
    put("A500", "x"), tl_recalc();
    CHECK(!tl_insert(false, 3, 1) && tl_insert(false, 3, -1), "the last row can't be pushed off");
    tl_clear(), put("A1", "Mon"), put("B1", "5"), put("B2", "10"), put("C1", "=B1*2"), put("D1", "Nov");
    tl_fill(0, 0, 3, 8, false, true), tl_recalc();
    CHECK(!strcmp(get("A8"), "Mon") && !strcmp(get("B9"), "45") && !strcmp(get("C9"), "90") && !strcmp(get("D3"), "Jan"), "series: %s %s %s %s", get("A8"), get("B9"), get("C9"), get("D3"));
    tl_fill(1, 0, 1, 3, false, false), tl_recalc();
    CHECK(!strcmp(get("B4"), "5"), "copied down: %s", get("B4"));

    /* files */
    tl_cell[TL_AT(2, 2)].look = TF_BOLD | TF_EURO | TF_MIDDLE | 5 << 6, tl_wide[3] = 140;
    int k = tl_pack(a, sizeof a);
    tl_clear();
    CHECK(k > 0 && tl_unpack(a, k) && tl_pack(b, sizeof b) == k && !memcmp(a, b, (size_t)k), "there and back");
    CHECK(!tl_unpack("Ledg", 4) && !tl_unpack("Ledger 2\nc A1 000 5\n", 20), "not ours");
    srand(5);
    for (int i = 0; i < 3000; i++) {    /* damaged ones do no harm */
        memcpy(b, a, (size_t)k);
        for (int j = 0; j < 12; j++)
            b[9 + rand() % (k - 9)] = (char)rand();
        tl_unpack(b, k), tl_recalc();
        checks++;
    }
    tl_clear();
    const char *csv = "\xef\xbb\xbfName,\"Big, \"\"red\"\" one\",3\r\n\r\n\"two\nlines\",=B1,-4.50,\r\nlast";
    CHECK(!tl_read_table(csv, (int)strlen(csv), 0, 0), "a table");
    tl_recalc();
    CHECK(!strcmp(get("B1"), "Big, \"red\" one") && !strcmp(get("A3"), "two lines") && !strcmp(get("C3"), "-4.5") && !strcmp(get("A4"), "last"), "read: %s|%s|%s|%s", get("B1"), get("A3"), get("C3"), get("A4"));
    int cols, rows = tl_used(&cols);
    CHECK(rows == 4 && cols == 3, "%d rows, %d columns", rows, cols);
    k = tl_write_table(a, sizeof a, 0, 0, cols - 1, rows - 1, ',');
    a[k] = 0;
    CHECK(!strcmp(a, "Name,\"Big, \"\"red\"\" one\",3\n,,\ntwo lines,\"Big, \"\"red\"\" one\",-4.5\nlast,,\n"), "written: %s", a);

    /* a full sheet: undo lets the oldest go, and never writes past its end */
    for (int i = 0; i < TL_CELLS; i++)
        memset(tl_cell[i].text, 'x', TL_ENTRY), tl_cell[i].text[TL_ENTRY] = 0, tl_cell[i].look = 511 & ~7;
    tl_now = 0;
    for (int i = 0; i < 5; i++)
        CHECK(tl_keep() && tl_now >= 1 && tl_from[tl_now] <= (int)sizeof tl_past, "kept a full one");
    /* rubbish typed in, and dropped into formulas */
    static const char *const bits[] = { "A1", "B2:C3", "SUM(", ")", "(", "+", "-", "*", "/", "^", "%", "&", "\"", "\"a\"", ",", "IF(", "LOOKUP(", "$", "=", "<", ">", "9", ".5", "#REF!", "SUMIF(", "A1:A500", "MEDIAN(", " ", "LEFT(", "ROUND(", "\xa3", "Z500" };
    tl_clear();
    for (int i = 0; i < 20000; i++) {
        char f[TL_ENTRY + 20] = "=";
        for (int j = rand() % 12; j >= 0; j--)
            strcat(f, bits[rand() % (int)(sizeof bits / sizeof *bits)]);
        tl_type(rand() % 3, rand() % 3, f);
        tl_shift(f, a, rand() % 3, rand() % 9 - 4 * (i & 1), rand() % 9 - 4);
        if (i % 4 == 0)
            tl_recalc();
        checks++;
    }
    printf("ledger: %d checks, %d failed\n", checks, bad);
    return bad != 0;
}
