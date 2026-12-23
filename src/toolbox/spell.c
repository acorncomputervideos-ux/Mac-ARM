/* Spelling, for every program: see spell.h; wordlist.c does the looking up.
 * Original code. */
#include "toolbox/spell.h"
#include "toolbox/wordlist.h"
#include "errors.h"
#include "heap.h"
#include "kprintf.h"
#include "settings.h"
#include "vfs.h"

#define LIST_PATH "/boot/ninefold/Dictionary"
#define MINE_PATH "/boot/ninefold/Preferences/My Words"
enum { MINE = 64 * 1024 };              /* bytes of learned words */
static struct wordlist list;
static bool tried;
static char *mine;                      /* each with a new line after it */
static uint32_t mine_n, kept_n;         /* the first kept_n bytes are in the file */

static void load(void)
{
    void *p;
    uint32_t n;
    if (tried)
        return;
    tried = true;
    if (!vfs_read_file(LIST_PATH, &p, &n, 4 << 20) && !wl_open(&list, p, n))
        kfree(p);
    if (!(mine = kmalloc(MINE + 1)))
        return;
    if (!vfs_read_file(MINE_PATH, &p, &n, MINE - WL_LETTERS - 1)) {
        for (uint32_t i = 0; i < n; i++)
            mine[mine_n++] = ((char *)p)[i] == '\r' ? '\n' : ((char *)p)[i];
        kfree(p);
        if (mine_n && mine[mine_n - 1] != '\n')
            mine[mine_n++] = '\n';
    }
    kept_n = mine_n;
}
static int same(const char *a, const char *b, int n)    /* a small letter in the list will do for a capital */
{
    for (int i = 0; i < n; i++)
        if (a[i] != b[i] && !(b[i] == '\'' && a[i] == (char)0xd5) && !(i == 0 && b[i] == (char)wl_low(a[i])))
            return 0;
    return 1;
}
static bool learned(const char *s, int n)
{
    for (uint32_t i = 0, k; mine && i < mine_n; i = k + 1) {
        for (k = i; k < mine_n && mine[k] != '\n'; k++)
            ;
        if (k - i == (uint32_t)n && same(s, mine + i, n))
            return true;
    }
    return false;
}

int16_t NFSpellEnglish(int16_t english)
{
    if (english == nfBritish || english == nfAmerican) {
        settings_set("spelling.english", english ? "american" : "british");
        settings_save();
    }
    /* until it is chosen: American for an American keyboard, if that was chosen */
    const char *s = settings_get("spelling.english", strcmp(settings_get("keyboard.layout", ""), "U.S.") ? "british" : "american");
    return s[0] == 'a' ? nfAmerican : nfBritish;
}
bool NFSpellGood(const char *word, int16_t n)
{
    load();
    if (n <= 0 || wl_good(&list, word, n, NFSpellEnglish(-1)))
        return true;
    while (n && (*word == '\'' || *word == (char)0xd5))
        word++, n--;
    while (n && (word[n - 1] == '\'' || word[n - 1] == (char)0xd5))
        n--;
    return learned(word, n) || (n > 3 && word[n - 1] == 's' && (word[n - 2] == '\'' || word[n - 2] == (char)0xd5) && learned(word, n - 2));
}
void NFSpellSuggest(const char *word, int16_t n, NFSpellings *out)
{
    load();
    out->n = (int16_t)wl_suggest(&list, word, n, NFSpellEnglish(-1), out->word, 8);
}
OSErr NFSpellLearn(const char *word, int16_t n, bool forGood)
{
    load();
    while (n > 0 && (*word == '\'' || *word == (char)0xd5))
        word++, n--;
    while (n > 0 && (word[n - 1] == '\'' || word[n - 1] == (char)0xd5))
        n--;
    if (n < 1 || n > WL_LETTERS || !mine)
        return paramErr;
    if (mine_n + (uint32_t)n + 1 > MINE)
        return memFullErr;
    uint32_t at = mine_n;
    if (forGood) {                      /* before those that are only for now */
        memmove(mine + kept_n + n + 1, mine + kept_n, mine_n - kept_n);
        at = kept_n;
        kept_n += (uint32_t)n + 1;
    }
    for (int i = 0; i < n; i++)
        mine[at++] = word[i] == (char)0xd5 ? '\'' : word[i] == '\n' ? ' ' : word[i];
    mine[at] = '\n';
    mine_n += (uint32_t)n + 1;
    return !forGood || !vfs_write_file(MINE_PATH, mine, kept_n) ? noErr : ioErr;
}
