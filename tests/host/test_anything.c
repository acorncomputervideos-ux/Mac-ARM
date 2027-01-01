/* Find Anything (src/kernel/anything.c) on a sample card from
 * tools/mksdimg.py, with a Jukebox library, a diary and a list of letters
 * put on it first; its sums; and nonsense typed at it. Original code.
 *
 *     test_anything SD.img */
#include "vfs_shims.h"
#include "anything.h"

static int fails;
#define CHECK(c, ...) do { if (!(c)) { printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); fails++; } } while (0)
void thread_sleep_ms(uint64_t ms) { (void)ms; }

static struct any_hit h[20];
static int find(const char *t) { memset(h, 0, sizeof h); int n = any_find(t, h, 20); for (int i = 1; i < n; i++) CHECK(h[i].score <= h[i - 1].score, "%s: in order", t); return n; }
static void first(const char *t, enum any_kind k, const char *name)
{
    int n = find(t);
    CHECK(n && h[0].kind == k && !strcmp(h[0].name, name), "%s: first is %s (%d), not %s", t, n ? h[0].name : "nothing", n ? (int)h[0].kind : -1, name);
}
static void sum(const char *t, const char *is)
{
    char b[64] = "no";
    bool ok = any_sum(t, b, sizeof b);
    CHECK(is ? ok && !strcmp(b, is) : !ok, "%s is %s, not %s", t, is ? is : "no sum", b);
}

int main(int argc, char **argv)
{
    if (argc != 2 || !load_image(argv[1]))
        return 2;
    mem_dev.nblocks = img_len / 512;
    uint32_t a = img[0x1be + 8] | img[0x1be + 9] << 8 | img[0x1be + 10] << 16, b = img[0x1be + 12] | img[0x1be + 13] << 8 | img[0x1be + 14] << 16 | (uint32_t)img[0x1be + 15] << 24;
    CHECK(!vfs_mount_fat(blockdev_partition(&mem_dev, "sd0p1", a, b)), "mount the card");
    vfs_mkdir("/NINEBOOT/ninefold/Preferences");
    static const char lib[] = "NFJUKEBOX\t1\nO\tvolume\t80\nS\t/boot/Music/01 Platinum Morning.mp3\tPlatinum Morning\tThe Ninefolds\tStart Up\tPop\t1\t1999\t60000\t9\n"
                              "S\t/NINEBOOT/Music/Nowhere.mp3\tCaf\x8e Blue\tSomebody\t\t\t0\t0\t0\t0\nL\tMine\nI\t/boot/Music/Nowhere.mp3\nS\tbroken\nS\t\n";
    static const char days[] = "2026-12-25 --:-- 0060 yearly none 3 Christmas dinner at Mum's\n2027-02-03 09:30 0060 once 0015 1 Dentist\n";
    static const char post[] = "71\tAnne Example\tHolidays in August\n70\tThe Bank\tYour statement\nrubbish\n\n9";
    CHECK(!vfs_write_file("/boot/ninefold/Preferences/Jukebox Library", lib, sizeof lib - 1), "a library");
    CHECK(!vfs_write_file("/boot/ninefold/Preferences/Calendar", days, sizeof days - 1), "a diary");
    CHECK(!vfs_write_file("/boot/ninefold/Preferences/Letterbox List", post, sizeof post - 1), "letters");
    any_known(ANY_SETTING, "Wi-Fi", "wifi wireless internet", 10);
    any_known(ANY_SETTING, "Appearance", "theme dark night", 1);
    any_known(ANY_ACTION, "Shut Down", "off power", 3);
    first("shut", ANY_ACTION, "Shut Down");             /* before it has looked at the disks */
    for (int again = 0; again < 3; again++) {
        any_gather();
        CHECK(any_fresh(), "looked");
        any_fresh();
        CHECK(!any_fresh(), "once");
    }
    printf("anything: %d things\n", any_count());
    first("sample app", ANY_APP, "Sample App");
    first("SAMPLE A", ANY_APP, "Sample App");
    first("sa", ANY_APP, "Sample App");
    first("wifi", ANY_SETTING, "Wi-Fi");
    first("wi", ANY_SETTING, "Wi-Fi");
    first("dark", ANY_SETTING, "Appearance");
    first("plat", ANY_SONG, "Platinum Morning");
    CHECK(!strcmp(h[0].path, "/NINEBOOT/Music/01 Platinum Morning.mp3") && !strcmp(h[0].more, "The Ninefolds, Start Up"), "its file: %s; %s", h[0].path, h[0].more);
    CHECK(find("platinum morning") == 1, "a song is there once");
    first("ninefolds platinum", ANY_SONG, "Platinum Morning");
    first("caf\xc3\xa9", ANY_SONG, "Caf\xc3\xa9 Blue");
    first("dentist", ANY_DATE, "Dentist");
    CHECK(!strcmp(h[0].more, "3 February 2027, 9:30"), "when: %s", h[0].more);
    first("august", ANY_LETTER, "Holidays in August");
    CHECK(h[0].ref == 71, "its number");
    first("bank statement", ANY_LETTER, "Your statement");
    first("waltz", ANY_SONG, "02 Startup Chime Waltz.mp3");
    first("read me first", ANY_FILE, "Read me first.txt");
    first("papers", ANY_FOLDER, "Papers");
    CHECK(!strcmp(h[0].more, "NINEBOOT"), "where: %s", h[0].more);
    CHECK(!find("Aurora Night"), "the system's own folder is left out");
    CHECK(!find(".") || h[0].name[0] != '.', "no hidden files");
    CHECK(!find("zzqx") && !find("") && !find("    "), "nothing");
    int within = 0;
    for (int i = 0, n = find("long"); i < n; i++)
        within += h[i].within;
    printf("anything: \"long\" is inside %d texts\n", within);
    /* a text with the word only inside, and one in rich text */
    CHECK(!vfs_write_file("/boot/Papers/Plain.txt", "Milk,\r\nbread  and PARSNIPS", 26), "write");
    CHECK(!vfs_write_file("/boot/Papers/Rich.rtf", "{\\rtf1\\ansi\\b Turnips\\b0 and\\par swedes}", 41), "write");
    any_gather(), any_fresh();
    CHECK(find("parsnips") == 1 && h[0].within && !strcmp(h[0].name, "Plain.txt"), "inside a text");
    CHECK(find("turnips swedes") == 1 && !strcmp(h[0].name, "Rich.rtf"), "inside rich text");
    CHECK(!find("ansi rtf1") || strcmp(h[0].name, "Rich.rtf"), "not its codes");

    sum("2+2", "4"), sum("12 x 7.5", "90"), sum("12*7.5=", "90"), sum("(1+2)*3-4/2", "7"), sum("10/4", "2.5"), sum("1/3", "0.333333"), sum("2/3", "0.666667");
    sum("15% of 80", "12"), sum("-3+1", "-2"), sum("-(2+3)", "-5"), sum("1,234,567*2", "2,469,134"), sum("0.1+0.2", "0.3"), sum("1000000*1000000", "1,000,000,000,000");
    sum("999999-0.000001", "999,998.999999"), sum("5", NULL), sum("5/0", NULL), sum("3+", NULL), sum("x", NULL), sum("7-eleven", NULL), sum("(2", NULL), sum("", NULL), sum("-", NULL);
    sum("999999999999*999999999999", NULL), sum("99999999999999999999", NULL), sum("-7/2", "-3.5"), sum("1-1", "0"), sum("50%", "0.5");
    srand(7);
    for (int i = 0; i < 20000; i++) {
        static const char of[] = "0123456789+-*/()%.x, of=aeWi\xc3\xa9";
        char t[64], o[64];
        int n = rand() % 62;
        for (int k = 0; k < n; k++)
            t[k] = of[(unsigned)rand() % (sizeof of - 1)];
        t[n] = 0;
        any_sum(t, o, sizeof o);
        if (i < 2000)
            any_find(t, h, 20);
    }
    if (fails)
        printf("anything: %d check(s) FAILED\n", fails);
    else
        printf("anything: all checks passed\n");
    return fails != 0;
}
