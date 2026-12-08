/*
 * Gazette - a small classic Mac application, original, written for
 * Ninefold to try the Toolbox calls of milestone 8i with a real compiler:
 * Retro68 and its open Multiversal Interfaces.
 *
 * Its window lists what a few of them answer: a long and a short date
 * and a time (International Utilities), words sorted with IUMagString,
 * the process it runs as (Process Manager), a round trip through the
 * clipboard (Scrap Manager), PackBits and UnpackBits, a date read back
 * from text and its weekday (Script Manager), KeyTranslate, TruncString,
 * Microseconds, temporary memory, and the Print Manager (no printer). File > Quit or Command-Q quits.
 */
#include <Multiverse.h>

#define P(s) ((ConstStr255Param)(s))

enum { kAppleMenu = 128, kFileMenu = 129, kQuitItem = 1 };
enum { kLong = 1, kShort, kSort, kProcess, kScrap, kPack, kParse, kKeys, kTemp, kCaption, kPrint };

static DialogPtr dlg;
static Boolean quitting;

/* ---- text ---- */
static void pcat(Str255 s, const char *c)
{
    while (*c && s[0] < 255)
        s[++s[0]] = (unsigned char)*c++;
}
static void pcatp(Str255 s, const unsigned char *p)
{
    for (int i = 1; i <= p[0] && s[0] < 255; i++)
        s[++s[0]] = p[i];
}
static void pcat_int(Str255 s, long v)
{
    char d[12], buf[14];
    int k = 0, n = 0;
    if (v < 0) {
        buf[n++] = '-';
        v = -v;
    }
    do {
        d[k++] = (char)('0' + v % 10);
        v /= 10;
    } while (v);
    while (k)
        buf[n++] = d[--k];
    buf[n] = 0;
    pcat(s, buf);
}

static void set_line(short item, const unsigned char *s)
{
    short type;
    Handle h;
    Rect r;
    GetDialogItem(dlg, item, &type, &h, &r);
    SetDialogItemText(h, s);
}

/* ---- the lines ---- */
#define WHEN 3879579900UL                       /* Tuesday, 8 December 2026, 1:05 PM */

static void dates(void)
{
    Str255 s = { 0 }, t;
    IUDateString(WHEN, longDate, t);
    pcatp(s, t);
    set_line(kLong, s);

    s[0] = 0;
    IUDateString(WHEN, shortDate, t);
    pcatp(s, t);
    pcat(s, " ");
    IUTimeString(WHEN, false, t);
    pcatp(s, t);
    pcat(s, IsMetric() ? ", metric" : ", inches");
    if (GetIntlResource(0) && GetIntlResource(1))
        pcat(s, ", itl0 and itl1");
    set_line(kShort, s);
}

static void sorted(void)
{
    static const char *words[] = { "zebra", "eclair", "apple", "\x83" "clair", "Apple", "banana" };
    enum { N = sizeof words / sizeof words[0] };
    const char *w[N];
    for (int i = 0; i < N; i++)
        w[i] = words[i];
    for (int i = 1; i < N; i++)                 /* insertion sort, IUMagString's order */
        for (int j = i; j > 0; j--) {
            const char *a = w[j - 1], *b = w[j];
            short la = 0, lb = 0;
            while (a[la]) la++;
            while (b[lb]) lb++;
            if (IUMagString((Ptr)a, (Ptr)b, la, lb) <= 0)
                break;
            w[j - 1] = b, w[j] = a;
        }
    Str255 s = { 0 };
    for (int i = 0; i < N; i++) {
        if (i)
            pcat(s, " ");
        pcat(s, w[i]);
    }
    set_line(kSort, s);
}

static void process(void)
{
    ProcessSerialNumber me, it = { 0, 0 };
    ProcessInfoRec info;
    Str255 name, s = { 0 };
    FSSpec spec;
    Boolean same = false;
    int count = 0;
    GetCurrentProcess(&me);
    info.processInfoLength = sizeof info;
    info.processName = name;
    info.processAppSpec = &spec;
    if (GetProcessInformation(&me, &info) != noErr) {
        set_line(kProcess, P("\pGetProcessInformation failed"));
        return;
    }
    while (GetNextProcess(&it) == noErr) {
        count++;
        Boolean b;
        if (SameProcess(&it, &me, &b) == noErr && b)
            same = true;
    }
    pcat(s, "Process: ");
    pcatp(s, name);
    pcat(s, info.processType == 'APPL' ? ", an APPL" : ", not an APPL");
    pcat(s, same ? ", found in the list of " : ", not in the list of ");
    pcat_int(s, count);
    set_line(kProcess, s);
}

static void scrap(void)
{
    static const char text[] = "Hello from the clipboard";
    Str255 s = { 0 };
    long off = 0;
    Handle h = NewHandle(0);
    ZeroScrap();
    PutScrap(sizeof text - 1, 'TEXT', (Ptr)text);
    long n = GetScrap(h, 'TEXT', &off);
    long none = GetScrap(NULL, 'PICT', &off);
    pcat(s, "Scrap: ");
    pcat_int(s, n);
    pcat(s, " bytes back, \"");
    HLock(h);
    for (long i = 0; i < n && i < 40; i++)
        s[++s[0]] = (unsigned char)(*h)[i];
    HUnlock(h);
    pcat(s, "\"; no PICT: ");
    pcat_int(s, none);
    DisposeHandle(h);
    set_line(kScrap, s);
}

static void packing(void)
{
    unsigned char raw[64], packed[80], back[64];
    for (int i = 0; i < 64; i++)
        raw[i] = i < 20 ? 0 : i < 30 ? (unsigned char)i : i < 60 ? 0xFF : (unsigned char)(i * 7);
    Ptr src = (Ptr)raw, dst = (Ptr)packed;
    PackBits(&src, &dst, 64);
    long n = dst - (Ptr)packed;
    src = (Ptr)packed, dst = (Ptr)back;
    UnpackBits(&src, &dst, 64);
    Boolean same = src - (Ptr)packed == n;
    for (int i = 0; i < 64; i++)
        same = same && back[i] == raw[i];
    unsigned char hex[4] = { 0 };
    StuffHex((Ptr)hex, P("\pCAFE"));
    Str255 s = { 0 };
    pcat(s, "PackBits: 64 bytes to ");
    pcat_int(s, n);
    pcat(s, same ? ", unpacked the same" : ", unpacked differently");
    pcat(s, hex[0] == 0xCA && hex[1] == 0xFE ? "; StuffHex CAFE" : "; StuffHex wrong");
    set_line(kPack, s);
}

static void parse(void)
{
    static const char text[] = "12/25/2026 and more";
    static const char *days[] = { "?", "Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday" };
    LongDateRec rec, back;
    long used = 0;
    unsigned long secs[2];                      /* a LongDateTime: 64 bits */
    Str255 s = { 0 };
    for (int i = 0; i < 14; i++)
        ((short *)&rec)[i] = 0;
    String2DateStatus st = StringToDate((Ptr)text, sizeof text - 1, NULL, &used, &rec);
    LongDateToSeconds(&rec, (ULONGINT *)secs);
    LongSecondsToDate((ULONGINT *)secs, &back);
    pcat(s, "StringToDate: ");
    pcat_int(s, back.month);
    pcat(s, "/");
    pcat_int(s, back.day);
    pcat(s, "/");
    pcat_int(s, back.year);
    pcat(s, ", a ");
    pcat(s, back.dayOfWeek >= 1 && back.dayOfWeek <= 7 ? days[back.dayOfWeek] : "?");
    pcat(s, ", day ");
    pcat_int(s, back.dayOfYear);
    pcat(s, "; ");
    pcat_int(s, used);
    pcat(s, " characters, status ");
    pcat_int(s, st);
    set_line(kParse, s);
}

static unsigned long microseconds(void)
{
    unsigned long lo;
    __asm__ volatile(".short 0xA193\n\tmove.l %%d0,%0" : "=d"(lo) : : "d0", "d1", "d2", "a0", "a1");
    return lo;
}

static void keys(void)
{
    UInt32 state = 0;
    long a = KeyTranslate(NULL, 0x00 | shiftKey, &state);      /* the A key, shifted */
    long q = KeyTranslate(NULL, 0x0C, &state);                  /* Q */
    Str255 s = { 0 }, t;
    pcat(s, "KeyTranslate: ");
    s[++s[0]] = (unsigned char)a;
    s[++s[0]] = (unsigned char)q;
    pcat(s, "; ");
    t[0] = 0;
    pcat(t, "a sentence much too long for sixty pixels");
    short r = TruncString(60, t, 0);
    pcatp(s, t);
    pcat(s, r == 1 ? " (truncated)" : " (not truncated)");
    unsigned long m0 = microseconds(), m1 = microseconds();
    pcat(s, m1 >= m0 ? "; time goes on" : "; time went back");
    set_line(kKeys, s);
}

static void temp(void)
{
    OSErr e = 1;
    Handle h = TempNewHandle(1000, &e);
    Str255 s = { 0 };
    pcat(s, "TempNewHandle: ");
    pcat(s, h && e == noErr ? "1000 bytes" : "failed");
    if (h) {
        pcat(s, GetHandleSize(h) == 1000 ? " (the size is right)" : " (wrong size)");
        TempDisposeHandle(h, &e);
    }
    pcat(s, TempFreeMem() > 0 ? "; some free" : "; none free");
    set_line(kTemp, s);
}

static void printing(void)
{
    Str255 s = { 0 };
    ProcPtr filter = NULL;
    THPrint h = (THPrint)NewHandleClear(sizeof(TPrint));
    PrOpen();
    short err = PrError();
    PrintDefault(h);
    pcat(s, "Print Manager: PrError ");
    pcat_int(s, err);
    pcat(s, ", a page of ");
    pcat_int(s, (*h)->prInfo.rPage.right);
    pcat(s, " x ");
    pcat_int(s, (*h)->prInfo.rPage.bottom);
    pcat(s, " at ");
    pcat_int(s, (*h)->prInfo.iHRes);
    pcat(s, " dpi");
    PrClose();
    DisposeHandle((Handle)h);
    pcat(s, GetStdFilterProc(&filter) == noErr && filter ? "; a standard filter" : "; no standard filter");
    set_line(kPrint, s);
}

static void do_menu(long choice)
{
    short menu = (short)(choice >> 16), item = (short)choice;
    if (menu == kFileMenu && item == kQuitItem)
        quitting = true;
    HiliteMenu(0);
}

int main(void)
{
    InitGraf(&qd.thePort);
    InitFonts();
    InitWindows();
    InitMenus();
    TEInit();
    InitDialogs(NULL);
    InitCursor();

    MenuHandle apple = NewMenu(kAppleMenu, P("\p\x14"));
    AppendMenu(apple, P("\pAbout Gazette"));
    InsertMenu(apple, 0);
    MenuHandle file = NewMenu(kFileMenu, P("\pFile"));
    AppendMenu(file, P("\pQuit/Q"));
    InsertMenu(file, 0);
    DrawMenuBar();

    dlg = GetNewDialog(128, NULL, (WindowPtr)-1);
    SetPort(dlg);
    dates();
    sorted();
    process();
    scrap();
    packing();
    parse();
    keys();
    temp();
    printing();

    while (!quitting) {
        EventRecord e;
        WindowPtr w;
        DialogPtr which;
        short item;
        if (!WaitNextEvent(everyEvent, &e, 30, NULL))
            continue;
        if (e.what == keyDown && (e.modifiers & cmdKey)) {
            do_menu(MenuKey((char)(e.message & charCodeMask)));
            continue;
        }
        if (e.what == mouseDown) {
            short part = FindWindow(e.where, &w);
            if (part == inMenuBar) {
                do_menu(MenuSelect(e.where));
                continue;
            }
            if (part == inGoAway && w == dlg) {
                if (TrackGoAway(w, e.where))
                    quitting = true;
                continue;
            }
            if (part == inDrag) {
                DragWindow(w, e.where, &qd.screenBits.bounds);
                continue;
            }
        }
        if (IsDialogEvent(&e))
            DialogSelect(&e, &which, &item);
    }
    return 0;
}
