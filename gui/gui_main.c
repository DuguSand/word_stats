/*
 * gui_main.c —— 单词统计与单词表管理系统 图形界面（Win32 / C11）
 *
 * 本图形界面与 word_stats.c 共享 word_stats.h 中声明的数据结构和函数；
 * 本文件只负责窗口、布局、输入输出交互，并通过这些接口调用核心逻辑。
 */
#include "gui.h"

#include <richedit.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define TOP_Y        74
#define MARGIN       20
#define GAP          16
#define RIGHT_W      392
#define RT_TOP_H     154
#define STATUS_H     32
#define LIST_EXTRA   172
GuiApp g;

#define HIGHLIGHT_MAX 5000

typedef struct {
    int start;
    int end;
} HighlightRange;

static HighlightRange *highlight_ranges = NULL;
static int highlight_cap = 0;
static int has_highlight = 0;
static int preclick_selected_index = -1;

typedef struct {
    int W;
    int H;
    RECT left;
    RECT rtop;
    RECT rbottom;
} Layout;

/* ------------------------------------------------------------------ */
/* 小工具                                                              */
/* ------------------------------------------------------------------ */
static wchar_t *u8_to_w(const char *s)
{
    int n;
    wchar_t *w;

    if (s == NULL) {
        return NULL;
    }
    n = MultiByteToWideChar(CP_UTF8, 0, s, -1, NULL, 0);
    if (n <= 0) {
        return NULL;
    }
    w = (wchar_t *)malloc((size_t)n * sizeof(wchar_t));
    if (w == NULL) {
        return NULL;
    }
    MultiByteToWideChar(CP_UTF8, 0, s, -1, w, n);
    return w;
}

static char *w_to_u8(const wchar_t *w)
{
    int n;
    char *s;

    if (w == NULL) {
        return NULL;
    }
    n = WideCharToMultiByte(CP_UTF8, 0, w, -1, NULL, 0, NULL, NULL);
    if (n <= 0) {
        return NULL;
    }
    s = (char *)malloc((size_t)n);
    if (s == NULL) {
        return NULL;
    }
    WideCharToMultiByte(CP_UTF8, 0, w, -1, s, n, NULL, NULL);
    return s;
}

static void ascii_to_w(const char *src, wchar_t *dst, size_t n)
{
    size_t i;

    if (n == 0) {
        return;
    }
    for (i = 0; i + 1 < n && src[i] != '\0'; i++) {
        dst[i] = (wchar_t)(unsigned char)src[i];
    }
    dst[i] = L'\0';
}

static HFONT make_font(int px, int weight, const wchar_t *face)
{
    return CreateFontW(-px, 0, 0, 0, weight, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
                       OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
                       DEFAULT_PITCH | FF_DONTCARE, face);
}

static void set_status(COLORREF color, const wchar_t *text)
{
    wcsncpy(g.status, text != NULL ? text : L"", 299);
    g.status[299] = L'\0';
    g.statusColor = color;
    if (g.hwnd != NULL) {
        InvalidateRect(g.hwnd, NULL, TRUE);
    }
}

static void set_status_fmt(COLORREF color, const wchar_t *fmt, ...)
{
    va_list ap;
    wchar_t buf[300];

    va_start(ap, fmt);
    _vsnwprintf(buf, 299, fmt, ap);
    va_end(ap);
    buf[299] = L'\0';
    set_status(color, buf);
}

static void show_error(const wchar_t *message)
{
    MessageBoxW(g.hwnd, message, L"单词统计与单词表管理系统", MB_OK | MB_ICONWARNING);
}

/* ------------------------------------------------------------------ */
/* 布局                                                                */
/* ------------------------------------------------------------------ */
static void calc_layout(int W, int H, Layout *L)
{
    int right_x = W - MARGIN - RIGHT_W;
    int bottom = H - (STATUS_H + 4);

    L->W = W;
    L->H = H;
    L->left.left = MARGIN;
    L->left.top = TOP_Y;
    L->left.right = right_x - GAP;
    L->left.bottom = bottom;
    L->rtop.left = right_x;
    L->rtop.top = TOP_Y;
    L->rtop.right = W - MARGIN;
    L->rtop.bottom = TOP_Y + RT_TOP_H;
    L->rbottom.left = right_x;
    L->rbottom.top = L->rtop.bottom + 12;
    L->rbottom.right = W - MARGIN;
    L->rbottom.bottom = bottom;
}

static void layout_children(int W, int H)
{
    Layout L;
    HWND h;
    int x;
    int y;
    int list_height;

    if (g.hEdit == NULL) {
        return;
    }
    calc_layout(W, H, &L);

    MoveWindow(g.hEdit, L.left.left + 16, L.left.top + 42,
               (L.left.right - L.left.left) - 32,
               (L.left.bottom - L.left.top) - 42 - 32, TRUE);

    x = W - MARGIN - 74;
    MoveWindow(GetDlgItem(g.hwnd, IDC_BTN_CLEAR), x, 24, 74, 30, TRUE);
    x -= 8 + 96;
    MoveWindow(GetDlgItem(g.hwnd, IDC_BTN_SAMPLE), x, 24, 96, 30, TRUE);
    x -= 8 + 108;
    MoveWindow(GetDlgItem(g.hwnd, IDC_BTN_OPEN), x, 24, 108, 30, TRUE);

    MoveWindow(GetDlgItem(g.hwnd, IDC_BTN_CASE), L.rtop.left + 16, L.rtop.top + 112,
               104, 30, TRUE);
    MoveWindow(GetDlgItem(g.hwnd, IDC_BTN_LINES), L.rtop.left + 126, L.rtop.top + 112,
               104, 30, TRUE);
    MoveWindow(GetDlgItem(g.hwnd, IDC_BTN_SAVE), L.rtop.left + 236, L.rtop.top + 112,
               136, 30, TRUE);

    MoveWindow(g.hSort, L.rbottom.left + 16, L.rbottom.top + 42, 156, 150, TRUE);
    MoveWindow(g.hSearch, L.rbottom.left + 180, L.rbottom.top + 42, 128, 30, TRUE);
    MoveWindow(GetDlgItem(g.hwnd, IDC_BTN_SEARCH), L.rbottom.left + 314,
               L.rbottom.top + 42, 60, 30, TRUE);

    list_height = (L.rbottom.bottom - L.rbottom.top) - LIST_EXTRA;
    MoveWindow(g.hList, L.rbottom.left + 16, L.rbottom.top + 82,
               (L.rbottom.right - L.rbottom.left) - 32, list_height, TRUE);

    y = L.rbottom.bottom - 82;
    MoveWindow(GetDlgItem(g.hwnd, IDC_BTN_ADD), L.rbottom.left + 16, y, 68, 30, TRUE);
    MoveWindow(GetDlgItem(g.hwnd, IDC_BTN_MODIFY), L.rbottom.left + 90, y, 68, 30, TRUE);
    MoveWindow(GetDlgItem(g.hwnd, IDC_BTN_DELETE), L.rbottom.left + 164, y, 56, 30, TRUE);
    MoveWindow(GetDlgItem(g.hwnd, IDC_BTN_REBUILD), L.rbottom.left + 226, y, 96, 30, TRUE);

    (void)h;

    InvalidateRect(g.hwnd, NULL, TRUE);
}

/* ------------------------------------------------------------------ */
/* 核心逻辑与数据的桥接                                                */
/* ------------------------------------------------------------------ */
/*
 * 从 RichEdit 读取文本。
 *   crlf != 0：段落标记返回为 CRLF，供原有 C 核心的逐行分析使用；
 *   crlf == 0：保持 RichEdit 内部 CR 形式，此时字符位置与 EM_EXSETSEL 的 CP 完全一致，
 *              用于高亮定位（不能拿 CRLF 文本的下标直接选中 RichEdit 范围）。
 */
static wchar_t *read_edit_text_mode(int crlf)
{
    GETTEXTLENGTHEX gtl;
    GETTEXTEX gt;
    LRESULT n;
    LRESULT got;
    wchar_t *buf;

    memset(&gtl, 0, sizeof(gtl));
    gtl.flags = GTL_NUMCHARS | GTL_PRECISE | (crlf ? GTL_USECRLF : 0);
    gtl.codepage = 1200;
    n = SendMessageW(g.hEdit, EM_GETTEXTLENGTHEX, (WPARAM)&gtl, 0);
    if (n < 0) {
        return NULL;
    }
    buf = (wchar_t *)malloc(((size_t)n + 2) * sizeof(wchar_t));
    if (buf == NULL) {
        return NULL;
    }
    buf[0] = L'\0';
    memset(&gt, 0, sizeof(gt));
    gt.cb = (DWORD)(((size_t)n + 2) * sizeof(wchar_t));
    gt.flags = crlf ? GT_USECRLF : 0;
    gt.codepage = 1200;
    got = SendMessageW(g.hEdit, EM_GETTEXTEX, (WPARAM)&gt, (LPARAM)buf);
    if (got < 0) {
        free(buf);
        return NULL;
    }
    if (got > n + 1) {
        got = n + 1;
    }
    buf[got] = L'\0';
    return buf;
}

static wchar_t *read_edit_text(void)
{
    return read_edit_text_mode(1);
}

static int is_ascii_word_w(wchar_t c)
{
    return c <= 0x7f && is_english_letter((unsigned char)c);
}

/* 清除当前高亮：将所有字符的背景恢复为卡片白色。 */
static void highlight_clear(void)
{
    CHARFORMAT2W cf;
    int old_suppress;

    if (!has_highlight) {
        return;
    }
    memset(&cf, 0, sizeof(cf));
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_BACKCOLOR;
    cf.crBackColor = COL_CARD;
    old_suppress = g.suppressChange;
    g.suppressChange = 1;
    SendMessageW(g.hEdit, EM_SETCHARFORMAT, SCF_ALL, (LPARAM)&cf);
    g.suppressChange = old_suppress;
    has_highlight = 0;
    InvalidateRect(g.hEdit, NULL, TRUE);
}

/*
 * 按与核心相同的单词规则扫描左侧文本，并高亮所有匹配范围。
 * 返回实际高亮的片段数；匹配总数通过 total_out 返回。
 */
static int highlight_word_in_text(const char *word, int *total_out, int *truncated_out)
{
    wchar_t *text;
    size_t wlen;
    int n;
    int i;
    int total = 0;
    int stored = 0;
    int truncated = 0;
    int storage_failed = 0;

    *total_out = 0;
    *truncated_out = 0;
    highlight_clear();
    if (word == NULL || word[0] == '\0') {
        return 0;
    }
    text = read_edit_text_mode(0);
    if (text == NULL) {
        return -1;
    }
    wlen = strlen(word);
    n = (int)wcslen(text);
    for (i = 0; i < n; ) {
        int start;
        int end;
        int k;
        int match = 1;

        if (!is_ascii_word_w(text[i])) {
            i++;
            continue;
        }
        start = i;
        while (i < n && is_ascii_word_w(text[i])) {
            i++;
        }
        end = i;
        if ((size_t)(end - start) != wlen) {
            continue;
        }
        for (k = 0; k < (int)wlen; k++) {
            if (to_lower_letter((unsigned char)text[start + k]) != word[k]) {
                match = 0;
                break;
            }
        }
        if (!match) {
            continue;
        }
        total++;
        if (stored < HIGHLIGHT_MAX && !storage_failed) {
            if (stored == highlight_cap) {
                int newcap = highlight_cap == 0 ? 64 : highlight_cap * 2;
                HighlightRange *grown;
                if (newcap > HIGHLIGHT_MAX) {
                    newcap = HIGHLIGHT_MAX;
                }
                grown = (HighlightRange *)realloc(highlight_ranges,
                                                  (size_t)newcap * sizeof(*grown));
                if (grown == NULL) {
                    storage_failed = 1;
                    truncated = 1;
                    continue;
                }
                highlight_ranges = grown;
                highlight_cap = newcap;
            }
            highlight_ranges[stored].start = start;
            highlight_ranges[stored].end = end;
            stored++;
        } else if (stored >= HIGHLIGHT_MAX) {
            truncated = 1;
        }
    }
    free(text);
    *total_out = total;
    *truncated_out = truncated;

    if (stored > 0) {
        CHARRANGE saved_sel;
        POINT saved_scroll;
        CHARFORMAT2W cf;
        int r;
        int old_suppress;

        old_suppress = g.suppressChange;
        g.suppressChange = 1;
        SendMessageW(g.hEdit, EM_EXGETSEL, 0, (LPARAM)&saved_sel);
        memset(&saved_scroll, 0, sizeof(saved_scroll));
        SendMessageW(g.hEdit, EM_GETSCROLLPOS, 0, (LPARAM)&saved_scroll);
        SendMessageW(g.hEdit, WM_SETREDRAW, FALSE, 0);
        memset(&cf, 0, sizeof(cf));
        cf.cbSize = sizeof(cf);
        cf.dwMask = CFM_BACKCOLOR;
        cf.crBackColor = RGB(255, 239, 153);
        for (r = 0; r < stored; r++) {
            CHARRANGE cr;
            cr.cpMin = highlight_ranges[r].start;
            cr.cpMax = highlight_ranges[r].end;
            SendMessageW(g.hEdit, EM_EXSETSEL, 0, (LPARAM)&cr);
            SendMessageW(g.hEdit, EM_SETCHARFORMAT, SCF_SELECTION, (LPARAM)&cf);
        }
        SendMessageW(g.hEdit, EM_EXSETSEL, 0, (LPARAM)&saved_sel);
        SendMessageW(g.hEdit, EM_SETSCROLLPOS, 0, (LPARAM)&saved_scroll);
        SendMessageW(g.hEdit, WM_SETREDRAW, TRUE, 0);
        InvalidateRect(g.hEdit, NULL, TRUE);
        has_highlight = 1;
        g.suppressChange = old_suppress;
    }
    return stored;
}

static void refresh_list(void)
{
    int i;

    highlight_clear();
    SendMessageW(g.hList, WM_SETREDRAW, FALSE, 0);
    ListView_DeleteAllItems(g.hList);
    if (g.hasData) {
        const WordNode *node = g.words.head;
        for (i = 0; node != NULL; node = node->next, i++) {
            wchar_t no[32];
            wchar_t word[80];
            wchar_t count[32];
            LVITEMW it;

            swprintf(no, 32, L"%d", i + 1);
            ascii_to_w(node->word, word, 80);
            swprintf(count, 32, L"%d", node->count);
            memset(&it, 0, sizeof(it));
            it.mask = LVIF_TEXT;
            it.iItem = i;
            it.pszText = no;
            ListView_InsertItem(g.hList, &it);
            ListView_SetItemText(g.hList, i, 1, word);
            ListView_SetItemText(g.hList, i, 2, count);
        }
    }
    SendMessageW(g.hList, WM_SETREDRAW, TRUE, 0);
    InvalidateRect(g.hList, NULL, TRUE);
    InvalidateRect(g.hwnd, NULL, TRUE);
}

/* 根据输入框中的文本重新构建 TextStats 与 WordList（先释放旧数据） */
static int analyze_now(void)
{
    wchar_t *wtext = read_edit_text();
    char *u8;
    int ok;

    if (wtext == NULL) {
        return 0;
    }
    u8 = w_to_u8(wtext);
    free(wtext);
    if (u8 == NULL) {
        set_status(COL_DANGER, L"文本编码转换失败。");
        return 0;
    }

    doc_free(&g.doc);
    doc_init(&g.doc);
    if (doc_set(&g.doc, u8, strlen(u8)) != 0) {
        free(u8);
        set_status(COL_DANGER, L"内存不足，分析失败。");
        return 0;
    }
    free(u8);

    text_stats_free(&g.stats);
    wl_free(&g.words);
    ok = analyze_document(&g.doc, &g.stats, &g.words);
    if (!ok) {
        g.hasData = 0;
        set_status(COL_DANGER, L"分析失败（内存不足）。");
        return 0;
    }
    g.hasData = 1;
    SendMessageW(g.hSort, CB_SETCURSEL, 0, 0);
    refresh_list();
    return 1;
}

/* 大小写转换按钮是切换按钮：开启后显示勾选并高亮，再次点击还原原文 */
static void set_case_toggle_state(int on)
{
    HWND hbtn = (g.hwnd != NULL) ? GetDlgItem(g.hwnd, IDC_BTN_CASE) : NULL;

    g.case_toggled = on ? 1 : 0;
    if (hbtn != NULL) {
        SetWindowTextW(hbtn, g.case_toggled ? L"大小写转换 ✓" : L"大小写转换");
        InvalidateRect(hbtn, NULL, TRUE);
    }
}

/* 用程序设置文本（不触发编辑框的防抖），随后立即分析 */
static void set_text_and_analyze(const wchar_t *text)
{
    highlight_clear();
    g.suppressChange = 1;
    SetWindowTextW(g.hEdit, text);
    g.suppressChange = 0;
    KillTimer(g.hwnd, IDT_ANALYZE);
    analyze_now();
    set_case_toggle_state(0);
}

static int load_text_file(const wchar_t *path)
{
    HANDLE h;
    LARGE_INTEGER li;
    DWORD len;
    DWORD got = 0;
    char *buf;
    size_t off = 0;
    int wn = 0;
    wchar_t *w;
    const wchar_t *base;
    wchar_t fileName[260];

    h = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                    OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        SetLastError(0);
        set_status_fmt(COL_DANGER, L"无法打开文件：%ls", path);
        MessageBoxW(g.hwnd, L"错误：无法打开所选文件。\n请确认文件存在并有读取权限。",
                    L"打开文件", MB_OK | MB_ICONWARNING);
        return 0;
    }
    if (!GetFileSizeEx(h, &li) || li.QuadPart < 0 || li.QuadPart > 20 * 1024 * 1024) {
        CloseHandle(h);
        set_status(COL_DANGER, L"文件过大（上限 20 MB），未载入。");
        MessageBoxW(g.hwnd, L"文件过大，暂不支持载入超过 20 MB 的文本文件。",
                    L"打开文件", MB_OK | MB_ICONWARNING);
        return 0;
    }
    len = (DWORD)li.QuadPart;
    buf = (char *)malloc((size_t)len + 1);
    if (buf == NULL) {
        CloseHandle(h);
        set_status(COL_DANGER, L"内存不足，文件未载入。");
        return 0;
    }
    while (got < len) {
        DWORD n = 0;
        if (!ReadFile(h, buf + got, len - got, &n, NULL) || n == 0) {
            CloseHandle(h);
            free(buf);
            set_status(COL_DANGER, L"读取文件失败。");
            MessageBoxW(g.hwnd, L"错误：读取文件失败。", L"打开文件", MB_OK | MB_ICONWARNING);
            return 0;
        }
        got += n;
    }
    CloseHandle(h);
    buf[len] = '\0';

    if (len >= 3 && (unsigned char)buf[0] == 0xEF && (unsigned char)buf[1] == 0xBB &&
        (unsigned char)buf[2] == 0xBF) {
        off = 3;
    }
    if (len > off) {
        wn = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, buf + off,
                                 (int)(len - off), NULL, 0);
    }
    if (len > off && wn <= 0) {
        free(buf);
        set_status(COL_DANGER, L"文件不是有效的 UTF-8 文本。");
        MessageBoxW(g.hwnd, L"所选文件不是有效的 UTF-8 文本。\n请将文件另存为 UTF-8 后再打开。",
                    L"打开文件", MB_OK | MB_ICONWARNING);
        return 0;
    }
    w = (wchar_t *)malloc((size_t)(wn + 1) * sizeof(wchar_t));
    if (w == NULL) {
        free(buf);
        set_status(COL_DANGER, L"内存不足，文件未载入。");
        return 0;
    }
    if (wn > 0) {
        MultiByteToWideChar(CP_UTF8, 0, buf + off, (int)(len - off), w, wn);
    }
    w[wn] = L'\0';
    free(buf);

    base = wcsrchr(path, L'\\');
    if (base == NULL) {
        base = wcsrchr(path, L'/');
    }
    base = (base != NULL) ? base + 1 : path;
    wcsncpy(fileName, base, 259);
    fileName[259] = L'\0';
    wcscpy(g.fileName, fileName);
    g.fromFile = 1;

    SetWindowTextW(g.hSearch, L"");
    set_text_and_analyze(w);
    free(w);
    set_status_fmt(COL_SUCCESS, L"已载入 %ls，分析完成。", g.fileName);
    return 1;
}

static void do_open_file(void)
{
    wchar_t path[2048];
    OPENFILENAMEW ofn;

    path[0] = L'\0';
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g.hwnd;
    ofn.lpstrFilter = L"文本文件 (*.txt;*.md;*.csv;*.log)\0*.txt;*.md;*.csv;*.log\0"
                      L"所有文件 (*.*)\0*.*\0\0";
    ofn.lpstrFile = path;
    ofn.nMaxFile = 2048;
    ofn.lpstrTitle = L"打开文本文件";
    ofn.Flags = OFN_EXPLORER | OFN_FILEMUSTEXIST | OFN_PATHMUSTEXIST | OFN_HIDEREADONLY;
    ofn.lpstrDefExt = L"txt";
    if (GetOpenFileNameW(&ofn)) {
        load_text_file(path);
    }
    SetFocus(g.hEdit);
}

static void do_load_sample(void)
{
    wchar_t path[2048];
    wchar_t *p;

    if (GetModuleFileNameW(NULL, path, 2047) == 0) {
        path[0] = L'\0';
    }
    p = wcsrchr(path, L'\\');
    if (p != NULL) {
        *(p + 1) = L'\0';
    } else {
        path[0] = L'\0';
    }
    wcscat(path, L"sample_text.txt");
    if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) {
        path[0] = L'\0';
        if (GetCurrentDirectoryW(2047, path) > 0) {
            wcscat(path, L"\\sample_text.txt");
        }
    }
    if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) {
        MessageBoxW(g.hwnd, L"未找到 sample_text.txt。\n请确认它位于程序目录或当前目录。",
                    L"加载样例", MB_OK | MB_ICONWARNING);
        return;
    }
    load_text_file(path);
}

static int write_converted_file(const wchar_t *path)
{
    HANDLE h;
    int i;
    const char nl = '\n';

    h = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) {
        return 0;
    }
    for (i = 0; i < g.stats.line_count; i++) {
        DWORD n = 0;
        const char *line = g.stats.lines[i].converted != NULL ? g.stats.lines[i].converted : "";
        DWORD len = (DWORD)strlen(line);
        if (!WriteFile(h, line, len, &n, NULL) || n != len) {
            CloseHandle(h);
            return 0;
        }
        if (!WriteFile(h, &nl, 1, &n, NULL) || n != 1) {
            CloseHandle(h);
            return 0;
        }
    }
    CloseHandle(h);
    return 1;
}

static void do_save_converted(void)
{
    wchar_t path[2048];
    OPENFILENAMEW ofn;

    if (!g.hasData || g.stats.line_count == 0) {
        show_error(L"当前文本为空，没有可保存的转换结果。");
        return;
    }
    wcscpy(path, L"converted.txt");
    memset(&ofn, 0, sizeof(ofn));
    ofn.lStructSize = sizeof(ofn);
    ofn.hwndOwner = g.hwnd;
    ofn.lpstrFilter = L"文本文件 (*.txt)\0*.txt\0所有文件 (*.*)\0*.*\0\0";
    ofn.lpstrFile = path;
    ofn.nMaxFile = 2048;
    ofn.lpstrTitle = L"另存大小写转换后的文本";
    ofn.lpstrDefExt = L"txt";
    ofn.Flags = OFN_EXPLORER | OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST;
    if (!GetSaveFileNameW(&ofn)) {
        return;
    }
    if (write_converted_file(path)) {
        wchar_t msg[2200];
        swprintf(msg, 2200, L"转换文本已保存：\n%ls", path);
        MessageBoxW(g.hwnd, msg, L"已保存", MB_OK | MB_ICONINFORMATION);
        set_status_fmt(COL_SUCCESS, L"转换文本已保存：%ls", path);
    } else {
        show_error(L"保存失败：无法写入所选文件。");
        set_status(COL_DANGER, L"保存转换文本失败。");
    }
}

static void do_toggle_case(void)
{
    wchar_t *text;
    wchar_t *converted_wide;
    char *u8;
    char *converted;
    size_t n;
    int upper_cnt = 0;
    int lower_cnt = 0;
    int next_state;

    if (!g.hasData) {
        return;
    }
    if (GetWindowTextLengthW(g.hEdit) == 0) {
        set_status(COL_AMBER, L"当前文本为空，没有可转换的内容。");
        return;
    }
    text = read_edit_text();
    if (text == NULL) {
        return;
    }
    u8 = w_to_u8(text);
    free(text);
    if (u8 == NULL) {
        set_status(COL_DANGER, L"文本编码转换失败。");
        return;
    }
    n = strlen(u8);
    converted = (char *)malloc(n + 1);
    if (converted == NULL) {
        free(u8);
        set_status(COL_DANGER, L"内存不足，大小写转换失败。");
        return;
    }
    count_and_convert(u8, converted, &upper_cnt, &lower_cnt);
    free(u8);
    converted_wide = u8_to_w(converted);
    free(converted);
    if (converted_wide == NULL) {
        set_status(COL_DANGER, L"内存不足，大小写转换失败。");
        return;
    }

    next_state = g.case_toggled ? 0 : 1;
    g.fromFile = 0;
    wcscpy(g.fileName, L"手动输入");
    set_text_and_analyze(converted_wide);
    free(converted_wide);
    set_case_toggle_state(next_state);
    if (next_state) {
        set_status(COL_SUCCESS, L"已完成大小写转换；再次点击“大小写转换”可还原原文。");
    } else {
        set_status(COL_SUCCESS, L"已还原为转换前的文本。");
    }
    SetFocus(g.hEdit);
}

static void do_line_details(void)
{
    if (!g.hasData) {
        return;
    }
    gui_dialog_lines(g.hwnd, &g.stats);
}

static void do_clear_text(void)
{
    if (GetWindowTextLengthW(g.hEdit) > 0) {
        if (MessageBoxW(g.hwnd, L"确定要清空当前文本吗？", L"清空文本",
                        MB_YESNO | MB_ICONQUESTION) != IDYES) {
            return;
        }
    }
    g.fromFile = 0;
    wcscpy(g.fileName, L"手动输入");
    SetWindowTextW(g.hSearch, L"");
    set_text_and_analyze(L"");
    set_status(COL_SUCCESS, L"文本已清空。");
    SetFocus(g.hEdit);
}

/* ------------------------------------------------------------------ */
/* 单词表操作                                                          */
/* ------------------------------------------------------------------ */
static int selected_word_index(void)
{
    return (int)SendMessageW(g.hList, LVM_GETNEXTITEM, (WPARAM)-1, LVNI_SELECTED);
}

/* 单词表选中项变化时，同步高亮左侧文本中该词的全部出现位置。 */
static void sync_highlight_with_selection(void)
{
    int idx = selected_word_index();
    int total = 0;
    int truncated = 0;
    int count;
    wchar_t *wordw;
    const WordNode *node;

    if (idx < 0 || idx >= g.words.size) {
        highlight_clear();
        return;
    }
    node = wl_node_at(&g.words, idx);
    if (node == NULL) {
        highlight_clear();
        return;
    }
    count = highlight_word_in_text(node->word, &total, &truncated);
    wordw = u8_to_w(node->word);
    if (count < 0) {
        set_status(COL_DANGER, L"内存不足，无法高亮单词。");
    } else if (total == 0) {
        set_status_fmt(COL_MUTED, L"单词“%ls”在当前文本中没有出现，无法高亮。",
                       wordw != NULL ? wordw : L"");
    } else if (truncated || count < total) {
        set_status_fmt(COL_AMBER, L"单词“%ls”共出现 %d 处，已高亮前 %d 处。",
                       wordw != NULL ? wordw : L"", total, count);
    } else {
        set_status_fmt(COL_SUCCESS, L"已在左侧高亮单词“%ls”的全部 %d 处出现。",
                       wordw != NULL ? wordw : L"", count);
    }
    free(wordw);
}

static void do_search_word(void)
{
    wchar_t raw[128];
    char *u8;
    char norm[MAX_WORD_LEN];
    wchar_t word[80];
    int idx;
    wchar_t msg[240];

    raw[0] = L'\0';
    SendMessageW(g.hSearch, WM_GETTEXT, (WPARAM)127, (LPARAM)raw);
    raw[127] = L'\0';
    if (raw[0] == L'\0') {
        set_status(COL_AMBER, L"请输入要查询的单词。");
        SetFocus(g.hSearch);
        return;
    }
    u8 = w_to_u8(raw);
    if (u8 == NULL || !normalize_word(u8, norm, sizeof(norm))) {
        free(u8);
        MessageBoxW(g.hwnd, L"单词只能由英文字母组成，长度不超过 63。", L"查询单词",
                    MB_OK | MB_ICONINFORMATION);
        set_status(COL_AMBER, L"查询词无效（仅支持英文字母）。");
        SetFocus(g.hSearch);
        return;
    }
    free(u8);
    ascii_to_w(norm, word, 80);
    idx = wl_find(&g.words, norm);
    if (idx < 0) {
        swprintf(msg, 240, L"未找到单词“%ls”。", word);
        MessageBoxW(g.hwnd, msg, L"查询单词", MB_OK | MB_ICONINFORMATION);
        set_status(COL_AMBER, msg);
        return;
    }
    ListView_SetItemState(g.hList, idx, LVIS_SELECTED | LVIS_FOCUSED,
                          LVIS_SELECTED | LVIS_FOCUSED);
    ListView_EnsureVisible(g.hList, idx, FALSE);
    SetFocus(g.hList);
    set_status_fmt(COL_SUCCESS, L"找到第 %d 个单词“%ls”，出现次数 %d。",
                   idx + 1, word, wl_node_at(&g.words, idx)->count);
}

static void do_sort_change(void)
{
    int sel = (int)SendMessageW(g.hSort, CB_GETCURSEL, 0, 0);

    if (!g.hasData) {
        return;
    }
    if (sel == 1) {
        wl_sort_by_count(&g.words);
        refresh_list();
        set_status(COL_SUCCESS, L"已按频次降序排列单词表。");
    } else if (sel == 2) {
        wl_sort_by_word(&g.words);
        refresh_list();
        set_status(COL_SUCCESS, L"已按单词升序排列单词表。");
    }
}

static void do_add_word(void)
{
    char cur[MAX_WORD_LEN] = "";
    int count = 1;
    wchar_t word[80];

    if (!g.hasData) {
        return;
    }
    for (;;) {
        WordInput in;
        if (!gui_dialog_word(g.hwnd, 0, cur, count, &in)) {
            return;
        }
        if (wl_find(&g.words, in.word) >= 0) {
            MessageBoxW(g.hwnd, L"该单词已存在；如需修改次数，请使用“修改…”。",
                        L"增加单词", MB_OK | MB_ICONINFORMATION);
            strcpy(cur, in.word);
            count = in.count;
            continue;
        }
        if (!wl_add_count(&g.words, in.word, in.count)) {
            show_error(L"内存不足，增加单词失败。");
            return;
        }
        refresh_list();
        ascii_to_w(in.word, word, 80);
        set_status_fmt(COL_SUCCESS, L"已增加单词“%ls”，出现次数 %d。", word, in.count);
        return;
    }
}

static void do_modify_word(void)
{
    int idx = selected_word_index();
    char cur[MAX_WORD_LEN];
    int count;
    wchar_t word[80];
    WordNode *node;

    if (!g.hasData) {
        return;
    }
    if (idx < 0 || idx >= g.words.size) {
        MessageBoxW(g.hwnd, L"请先在单词表中选择要修改的单词。", L"修改单词",
                    MB_OK | MB_ICONINFORMATION);
        return;
    }
    node = wl_node_at(&g.words, idx);
    if (node == NULL) {
        return;
    }
    memcpy(cur, node->word, MAX_WORD_LEN);
    count = node->count;
    for (;;) {
        WordInput in;
        int j;
        if (!gui_dialog_word(g.hwnd, 1, cur, count, &in)) {
            return;
        }
        j = wl_find(&g.words, in.word);
        if (j >= 0 && j != idx) {
            MessageBoxW(g.hwnd, L"该单词已存在，不能改成重复的单词。", L"修改单词",
                        MB_OK | MB_ICONINFORMATION);
            strcpy(cur, in.word);
            count = in.count;
            continue;
        }
        memcpy(node->word, in.word, strlen(in.word) + 1);
        node->count = in.count;
        refresh_list();
        ListView_SetItemState(g.hList, idx, LVIS_SELECTED | LVIS_FOCUSED,
                              LVIS_SELECTED | LVIS_FOCUSED);
        ascii_to_w(in.word, word, 80);
        set_status_fmt(COL_SUCCESS, L"已修改第 %d 个单词为“%ls”，出现次数 %d。",
                       idx + 1, word, in.count);
        return;
    }
}

static void do_delete_word(void)
{
    int idx = selected_word_index();
    wchar_t word[80];
    wchar_t msg[220];
    const WordNode *node;

    if (!g.hasData) {
        return;
    }
    if (idx < 0 || idx >= g.words.size) {
        MessageBoxW(g.hwnd, L"请先在单词表中选择要删除的单词。", L"删除单词",
                    MB_OK | MB_ICONINFORMATION);
        return;
    }
    node = wl_node_at(&g.words, idx);
    if (node == NULL) {
        return;
    }
    ascii_to_w(node->word, word, 80);
    swprintf(msg, 220, L"确定从单词表中删除“%ls”吗？", word);
    if (MessageBoxW(g.hwnd, msg, L"删除单词", MB_YESNO | MB_ICONQUESTION) != IDYES) {
        return;
    }
    if (wl_delete_at(&g.words, idx)) {
        refresh_list();
        set_status_fmt(COL_SUCCESS, L"已删除单词“%ls”。", word);
    }
}

static void do_rebuild_words(void)
{
    if (g.words.size > 0) {
        if (MessageBoxW(g.hwnd, L"将按当前左侧文本重新生成单词表，手动修改将被替换。\n继续吗？",
                        L"重建单词表", MB_YESNO | MB_ICONQUESTION) != IDYES) {
            return;
        }
    }
    KillTimer(g.hwnd, IDT_ANALYZE);
    if (analyze_now()) {
        set_status(COL_SUCCESS, L"已按当前文本重建单词表。");
    }
}

/* ------------------------------------------------------------------ */
/* 拖入文件                                                            */
/* ------------------------------------------------------------------ */
static void do_drop_files(HDROP drop)
{
    wchar_t path[2048];
    UINT count;

    count = DragQueryFileW(drop, 0xFFFFFFFF, NULL, 0);
    if (count > 0) {
        DragQueryFileW(drop, 0, path, 2047);
        DragFinish(drop);
        load_text_file(path);
        if (count > 1) {
            set_status(COL_SUCCESS, L"已载入拖入的第一个文件（其余文件已忽略）。");
        }
    } else {
        DragFinish(drop);
    }
}

static LRESULT CALLBACK ChildSubclassProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam,
                                          UINT_PTR idSubclass, DWORD_PTR refData)
{
    (void)idSubclass;
    (void)refData;
    if (hwnd == g.hList && msg == WM_LBUTTONDOWN) {
        preclick_selected_index = selected_word_index();
    }
    if (msg == WM_DROPFILES) {
        do_drop_files((HDROP)wParam);
        return 0;
    }
    if (hwnd == g.hSearch && msg == WM_KEYDOWN && wParam == VK_RETURN) {
        do_search_word();
        return 0;
    }
    return DefSubclassProc(hwnd, msg, wParam, lParam);
}

/* ------------------------------------------------------------------ */
/* 绘制                                                                */
/* ------------------------------------------------------------------ */
static void draw_text_rect(HDC hdc, int x, int y, int w, int h, const wchar_t *text,
                           HFONT font, COLORREF color, UINT fmt)
{
    HGDIOBJ old = SelectObject(hdc, font);
    RECT r;
    r.left = x;
    r.top = y;
    r.right = x + w;
    r.bottom = y + h;
    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, color);
    DrawTextW(hdc, text, -1, &r, fmt);
    SelectObject(hdc, old);
}

static void paint_card(HDC hdc, const RECT *r)
{
    HBRUSH br = CreateSolidBrush(COL_CARD);
    HPEN pen = CreatePen(PS_SOLID, 1, COL_BORDER);
    HGDIOBJ oldb = SelectObject(hdc, br);
    HGDIOBJ oldp = SelectObject(hdc, pen);

    RoundRect(hdc, r->left, r->top, r->right, r->bottom, 16, 16);
    SelectObject(hdc, oldp);
    SelectObject(hdc, oldb);
    DeleteObject(pen);
    DeleteObject(br);
}

static void get_word_footer(wchar_t *line1, size_t n1, wchar_t *line2, size_t n2)
{
    const WordNode *node;
    const WordNode *max_node = NULL;
    int once = 0;
    long long total;
    double avg;
    wchar_t word[80];

    line1[0] = L'\0';
    line2[0] = L'\0';
    if (g.words.size == 0) {
        wcsncpy(line1, L"单词表为空", n1 - 1);
        line1[n1 - 1] = L'\0';
        return;
    }
    total = wl_total(&g.words);
    avg = (double)total / g.words.size;
    for (node = g.words.head; node != NULL; node = node->next) {
        if (max_node == NULL || node->count > max_node->count) {
            max_node = node;
        }
        if (node->count == 1) {
            once++;
        }
    }
    swprintf(line1, n1, L"不同单词 %d 个 · 总次数 %lld 次 · 平均 %.2f 次",
             g.words.size, total, avg);
    ascii_to_w(max_node->word, word, 80);
    swprintf(line2, n2, L"最高频：%ls（%d 次） · 仅出现 1 次的单词：%d 个",
             word, max_node->count, once);
}

static void paint_main(HDC hdc, int W, int H)
{
    Layout L;
    RECT full;
    wchar_t val[64];
    wchar_t line1[160];
    wchar_t line2[160];
    int i;
    int x;
    int y;

    calc_layout(W, H, &L);
    SetRect(&full, 0, 0, W, H);
    FillRect(hdc, &full, g.brBg);

    /* 顶部标题 */
    draw_text_rect(hdc, 24, 12, 640, 32, L"单词统计与单词表管理系统", g.fTitle, COL_TEXT,
                   DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    draw_text_rect(hdc, 24, 44, 640, 20, L"单链表 · 文本统计 · 单词表管理", g.fSmall,
                   COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    /* 左侧文本卡片 */
    paint_card(hdc, &L.left);
    draw_text_rect(hdc, L.left.left + 16, L.left.top + 12, 140, 24, L"文本内容", g.fHeading,
                   COL_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    draw_text_rect(hdc, L.left.left + 150, L.left.top + 14, (L.left.right - L.left.left) - 166,
                   22, g.fileName, g.fSmall, COL_ACCENT, DT_RIGHT | DT_VCENTER | DT_SINGLELINE |
                   DT_END_ELLIPSIS);
    draw_text_rect(hdc, L.left.left + 16, L.left.bottom - 28, (L.left.right - L.left.left) - 32,
                   20, L"可直接输入或粘贴文本；把 .txt / .md / .csv / .log 文件拖到这里，或点击“打开文本…”选择文件。",
                   g.fTiny, COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    /* 右上文本统计卡片 */
    paint_card(hdc, &L.rtop);
    draw_text_rect(hdc, L.rtop.left + 16, L.rtop.top + 10, 200, 24, L"文本统计", g.fHeading,
                   COL_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    {
        const wchar_t *labels[4] = {L"大写字母", L"小写字母", L"英文单词", L"字符数"};
        wchar_t *values[4];
        wchar_t b0[32], b1[32], b2[32], b3[32];
        values[0] = b0; values[1] = b1; values[2] = b2; values[3] = b3;
        swprintf(b0, 32, L"%lld", g.hasData ? g.stats.total_upper : 0);
        swprintf(b1, 32, L"%lld", g.hasData ? g.stats.total_lower : 0);
        swprintf(b2, 32, L"%lld", g.hasData ? g.stats.total_words : 0);
        swprintf(b3, 32, L"%lld", g.hasData ? g.stats.total_chars : 0);
        for (i = 0; i < 4; i++) {
            x = L.rtop.left + 16 + i * 88;
            draw_text_rect(hdc, x, L.rtop.top + 34, 88, 30, values[i], g.fMetric, COL_ACCENT,
                           DT_CENTER | DT_VCENTER | DT_SINGLELINE);
            draw_text_rect(hdc, x, L.rtop.top + 66, 88, 18, labels[i], g.fSmall, COL_MUTED,
                           DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        }
    }
    swprintf(val, 64, L"%d 行 · %lld 字节", g.hasData ? g.stats.line_count : 0,
             g.hasData ? g.stats.total_chars : (long long)0);
    draw_text_rect(hdc, L.rtop.left + 16, L.rtop.top + 86, 360, 18, val, g.fSmall, COL_MUTED,
                   DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    /* 右下单词表卡片 */
    paint_card(hdc, &L.rbottom);
    draw_text_rect(hdc, L.rbottom.left + 16, L.rbottom.top + 10, 140, 24, L"单词表", g.fHeading,
                   COL_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    swprintf(val, 64, L"%d 个单词 · 共 %lld 次", g.hasData ? g.words.size : 0,
             g.hasData ? wl_total(&g.words) : (long long)0);
    draw_text_rect(hdc, L.rbottom.left + 120, L.rbottom.top + 12, 256, 22, val, g.fSmall,
                   COL_MUTED, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);

    get_word_footer(line1, 160, line2, 160);
    y = L.rbottom.bottom - 44;
    draw_text_rect(hdc, L.rbottom.left + 16, y, 360, 18, line1, g.fSmall,
                   COL_TEXT, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    draw_text_rect(hdc, L.rbottom.left + 16, y + 17, 360, 18, line2, g.fSmall,
                   COL_MUTED, DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    /* 状态栏 */
    {
        HPEN pen = CreatePen(PS_SOLID, 1, COL_BORDER);
        HGDIOBJ oldp = SelectObject(hdc, pen);
        MoveToEx(hdc, 0, H - STATUS_H, NULL);
        LineTo(hdc, W, H - STATUS_H);
        SelectObject(hdc, oldp);
        DeleteObject(pen);
    }
    {
        HBRUSH dot = CreateSolidBrush(g.statusColor);
        HGDIOBJ oldb = SelectObject(hdc, dot);
        HGDIOBJ oldp = SelectObject(hdc, GetStockObject(NULL_PEN));
        Ellipse(hdc, 21, H - 21, 31, H - 11);
        SelectObject(hdc, oldp);
        SelectObject(hdc, oldb);
        DeleteObject(dot);
    }
    draw_text_rect(hdc, 40, H - 27, W - 420, 22, g.status, g.fSmall, COL_TEXT,
                   DT_LEFT | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    draw_text_rect(hdc, W - 390, H - 27, 370, 22,
                   L"Ctrl+O 打开  ·  Ctrl+S 另存转换文本  ·  Ctrl+Enter / F5 分析",
                   g.fTiny, COL_MUTED, DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
}

static void on_paint(HWND hwnd)
{
    PAINTSTRUCT ps;
    HDC hdc = BeginPaint(hwnd, &ps);
    RECT rc;
    int W;
    int H;
    HDC mem;
    HBITMAP bmp;
    HGDIOBJ old;

    GetClientRect(hwnd, &rc);
    W = rc.right - rc.left;
    H = rc.bottom - rc.top;
    mem = CreateCompatibleDC(hdc);
    bmp = CreateCompatibleBitmap(hdc, W, H);
    old = SelectObject(mem, bmp);
    paint_main(mem, W, H);
    BitBlt(hdc, 0, 0, W, H, mem, 0, 0, SRCCOPY);
    SelectObject(mem, old);
    DeleteObject(bmp);
    DeleteDC(mem);
    EndPaint(hwnd, &ps);
}

/* ------------------------------------------------------------------ */
/* 主窗口控件创建与消息处理                                            */
/* ------------------------------------------------------------------ */
static int button_kind(int id)
{
    switch (id) {
    case IDC_BTN_OPEN: case IDC_BTN_SAVE: case IDC_BTN_ADD: case IDC_BTN_SEARCH:
        return 1; /* primary */
    case IDC_BTN_DELETE: case IDC_BTN_CLEAR:
        return 2; /* danger / quiet destructive */
    default:
        return 0; /* secondary */
    }
}

static COLORREF button_parent_bg(int id)
{
    switch (id) {
    case IDC_BTN_OPEN: case IDC_BTN_SAMPLE: case IDC_BTN_CLEAR:
        return COL_BG;
    default:
        return COL_CARD;
    }
}

static void draw_owner_button(const DRAWITEMSTRUCT *di)
{
    int id = (int)di->CtlID;
    int kind = button_kind(id);
    BOOL pressed = (di->itemState & ODS_SELECTED) != 0;
    BOOL disabled = (di->itemState & ODS_DISABLED) != 0;
    COLORREF bg;
    COLORREF fg;
    COLORREF border;
    COLORREF parent;
    HBRUSH b;
    HPEN pen;
    HGDIOBJ oldb;
    HGDIOBJ oldp;
    HGDIOBJ oldf;
    RECT r;
    wchar_t text[64];
    HFONT font;

    if (disabled) {
        bg = COL_BG;
        fg = RGB(160, 166, 176);
        border = COL_BORDER;
    } else if (kind == 1) {
        bg = pressed ? COL_ACCENT_DARK : COL_ACCENT;
        fg = RGB(255, 255, 255);
        border = bg;
    } else if (id == IDC_BTN_CASE && g.case_toggled) {
        bg = pressed ? COL_ACCENT_DARK : COL_ACCENT;
        fg = RGB(255, 255, 255);
        border = bg;
    } else if (kind == 2) {
        bg = pressed ? COL_DANGER_BG : COL_CARD;
        fg = COL_DANGER;
        border = RGB(252, 165, 165);
    } else {
        bg = pressed ? COL_ACCENT_SOFT : COL_CARD;
        fg = COL_TEXT;
        border = COL_BORDER;
    }
    parent = button_parent_bg(id);
    b = CreateSolidBrush(parent);
    FillRect(di->hDC, &di->rcItem, b);
    DeleteObject(b);

    b = CreateSolidBrush(bg);
    pen = CreatePen(PS_SOLID, 1, border);
    oldb = SelectObject(di->hDC, b);
    oldp = SelectObject(di->hDC, pen);
    r = di->rcItem;
    RoundRect(di->hDC, r.left, r.top, r.right, r.bottom, 14, 14);
    SelectObject(di->hDC, oldp);
    SelectObject(di->hDC, oldb);
    DeleteObject(pen);
    DeleteObject(b);

    GetWindowTextW(di->hwndItem, text, 63);
    font = (HFONT)SendMessageW(di->hwndItem, WM_GETFONT, 0, 0);
    if (font == NULL) {
        font = g.fButton;
    }
    oldf = SelectObject(di->hDC, font);
    SetBkMode(di->hDC, TRANSPARENT);
    SetTextColor(di->hDC, fg);
    InflateRect(&r, -2, -1);
    DrawTextW(di->hDC, text, -1, &r, DT_CENTER | DT_VCENTER | DT_SINGLELINE | DT_END_ELLIPSIS);
    SelectObject(di->hDC, oldf);
}

static void create_buttons(HWND hwnd)
{
    static const struct {
        int id;
        const wchar_t *text;
    } specs[] = {
        {IDC_BTN_OPEN, L"打开文本…"}, {IDC_BTN_SAMPLE, L"加载样例"}, {IDC_BTN_CLEAR, L"清空"},
        {IDC_BTN_CASE, L"大小写转换"}, {IDC_BTN_LINES, L"逐行明细"},
        {IDC_BTN_SAVE, L"另存文本…"}, {IDC_BTN_ADD, L"增加…"},
        {IDC_BTN_MODIFY, L"修改…"}, {IDC_BTN_DELETE, L"删除"},
        {IDC_BTN_REBUILD, L"重建词表"}, {IDC_BTN_SEARCH, L"查找"}
    };
    size_t i;

    for (i = 0; i < sizeof(specs) / sizeof(specs[0]); i++) {
        HWND hb = CreateWindowExW(0, L"BUTTON", specs[i].text,
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | BS_OWNERDRAW, 0, 0, 10, 10, hwnd,
            (HMENU)(INT_PTR)specs[i].id, g.hinst, NULL);
        if (hb != NULL) {
            SendMessageW(hb, WM_SETFONT, (WPARAM)g.fButton, TRUE);
        }
    }
}

static void create_controls(HWND hwnd)
{
    LVCOLUMNW col;
    HWND header;
    CHARFORMAT2W cf;

    g.hEdit = CreateWindowExW(0, L"RICHEDIT50W", L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | WS_VSCROLL | ES_MULTILINE | ES_AUTOVSCROLL |
        ES_WANTRETURN | ES_NOHIDESEL, 0, 0, 100, 100, hwnd,
        (HMENU)(INT_PTR)IDC_EDIT_MAIN, g.hinst, NULL);
    SendMessageW(g.hEdit, WM_SETFONT, (WPARAM)g.fEdit, TRUE);
    SendMessageW(g.hEdit, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(12, 12));
    SendMessageW(g.hEdit, EM_EXLIMITTEXT, 0, (LPARAM)0x7FFFFFFE);
    SendMessageW(g.hEdit, EM_SETBKGNDCOLOR, 0, (LPARAM)COL_CARD);
    /* RichEdit 默认不发送 EN_CHANGE；开启后编辑文本才能继续触发 350ms 防抖分析。 */
    SendMessageW(g.hEdit, EM_SETEVENTMASK, 0, (LPARAM)ENM_CHANGE);
    memset(&cf, 0, sizeof(cf));
    cf.cbSize = sizeof(cf);
    cf.dwMask = CFM_COLOR;
    cf.crTextColor = COL_TEXT;
    cf.dwEffects = 0;
    SendMessageW(g.hEdit, EM_SETCHARFORMAT, SCF_DEFAULT, (LPARAM)&cf);

    g.hSort = CreateWindowExW(0, WC_COMBOBOXW, L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | CBS_DROPDOWNLIST | WS_VSCROLL,
        0, 0, 156, 150, hwnd, (HMENU)(INT_PTR)IDC_COMBO_SORT, g.hinst, NULL);
    SendMessageW(g.hSort, WM_SETFONT, (WPARAM)g.fBody, TRUE);
    SendMessageW(g.hSort, CB_ADDSTRING, 0, (LPARAM)L"当前顺序");
    SendMessageW(g.hSort, CB_ADDSTRING, 0, (LPARAM)L"频次降序");
    SendMessageW(g.hSort, CB_ADDSTRING, 0, (LPARAM)L"单词升序");
    SendMessageW(g.hSort, CB_SETCURSEL, 0, 0);

    g.hSearch = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | WS_VISIBLE | WS_TABSTOP | ES_AUTOHSCROLL,
        0, 0, 128, 30, hwnd, (HMENU)(INT_PTR)IDC_EDIT_SEARCH, g.hinst, NULL);
    SendMessageW(g.hSearch, WM_SETFONT, (WPARAM)g.fBody, TRUE);
    SendMessageW(g.hSearch, EM_SETMARGINS, EC_LEFTMARGIN | EC_RIGHTMARGIN, MAKELPARAM(8, 8));
    SendMessageW(g.hSearch, EM_SETCUEBANNER, TRUE, (LPARAM)L"查询单词…");
    SendMessageW(g.hSearch, EM_SETLIMITTEXT, 127, 0);

    g.hList = CreateWindowExW(0, WC_LISTVIEWW, L"",
        WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS |
        LVS_NOSORTHEADER, 0, 0, 360, 200, hwnd, (HMENU)(INT_PTR)IDC_LIST_WORDS, g.hinst, NULL);
    ListView_SetExtendedListViewStyle(g.hList, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
    SendMessageW(g.hList, WM_SETFONT, (WPARAM)g.fBody, TRUE);
    memset(&col, 0, sizeof(col));
    col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT;
    col.fmt = LVCFMT_LEFT;
    col.cx = 54; col.pszText = L"序号"; ListView_InsertColumn(g.hList, 0, &col);
    col.cx = 190; col.pszText = L"单词"; ListView_InsertColumn(g.hList, 1, &col);
    col.cx = 96; col.pszText = L"出现次数"; ListView_InsertColumn(g.hList, 2, &col);
    header = ListView_GetHeader(g.hList);
    if (header != NULL) {
        SendMessageW(header, WM_SETFONT, (WPARAM)g.fSmall, TRUE);
    }
    create_buttons(hwnd);

    DragAcceptFiles(hwnd, TRUE);
    DragAcceptFiles(g.hEdit, TRUE);
    DragAcceptFiles(g.hList, TRUE);
    SetWindowSubclass(g.hEdit, ChildSubclassProc, 1, 0);
    SetWindowSubclass(g.hSearch, ChildSubclassProc, 2, 0);
    SetWindowSubclass(g.hList, ChildSubclassProc, 3, 0);
}

static void on_command(WPARAM wParam, LPARAM lParam)
{
    int id = LOWORD(wParam);
    int code = HIWORD(wParam);

    if (id == IDC_COMBO_SORT && code == CBN_SELCHANGE) {
        do_sort_change();
        return;
    }
    if ((HWND)lParam == g.hEdit && code == EN_CHANGE) {
        if (g.suppressChange) {
            return;
        }
        if (g.fromFile) {
            g.fromFile = 0;
            wcscpy(g.fileName, L"手动输入");
        }
        if (g.case_toggled) {
            set_case_toggle_state(0);
        }
        SetTimer(g.hwnd, IDT_ANALYZE, 350, NULL);
        set_status(COL_AMBER, L"文本已修改，正在等待重新分析…");
        InvalidateRect(g.hwnd, NULL, TRUE);
        return;
    }
    if (code != BN_CLICKED) {
        return;
    }
    switch (id) {
    case IDC_BTN_OPEN:      do_open_file(); break;
    case IDC_BTN_SAMPLE:    do_load_sample(); break;
    case IDC_BTN_CLEAR:     do_clear_text(); break;
    case IDC_BTN_CASE:      do_toggle_case(); break;
    case IDC_BTN_LINES:     do_line_details(); break;
    case IDC_BTN_SAVE:      do_save_converted(); break;
    case IDC_BTN_ADD:       do_add_word(); break;
    case IDC_BTN_MODIFY:    do_modify_word(); break;
    case IDC_BTN_DELETE:    do_delete_word(); break;
    case IDC_BTN_REBUILD:   do_rebuild_words(); break;
    case IDC_BTN_SEARCH:    do_search_word(); break;
    default: break;
    }
}

static LRESULT CALLBACK main_wnd_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    switch (msg) {
    case WM_CREATE:
        g.hwnd = hwnd;
        g.suppressChange = 1;
        create_controls(hwnd);
        g.suppressChange = 0;
        {
            RECT cr;
            GetClientRect(hwnd, &cr);
            layout_children(cr.right - cr.left, cr.bottom - cr.top);
        }
        analyze_now();
        set_status(COL_MUTED, L"就绪：可直接输入文本，或点击“打开文本…” / 拖入文件。");
        return 0;
    case WM_SIZE:
        if (g.hEdit != NULL) {
            layout_children(LOWORD(lParam), HIWORD(lParam));
        }
        return 0;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *mii = (MINMAXINFO *)lParam;
        RECT rc = {0, 0, 960, 620};
        AdjustWindowRectEx(&rc, WS_OVERLAPPEDWINDOW, FALSE, 0);
        mii->ptMinTrackSize.x = rc.right - rc.left;
        mii->ptMinTrackSize.y = rc.bottom - rc.top;
        return 0;
    }
    case WM_PAINT:
        on_paint(hwnd);
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_CTLCOLOREDIT:
    case WM_CTLCOLORSTATIC: {
        HDC hdc = (HDC)wParam;
        SetTextColor(hdc, COL_TEXT);
        SetBkColor(hdc, COL_CARD);
        return (LRESULT)g.brCard;
    }
    case WM_DRAWITEM:
        draw_owner_button((const DRAWITEMSTRUCT *)lParam);
        return TRUE;
    case WM_COMMAND:
        on_command(wParam, lParam);
        return 0;
    case WM_NOTIFY: {
        NMHDR *nm = (NMHDR *)lParam;
        if (nm->hwndFrom == g.hList && nm->code == NM_CLICK) {
            NMITEMACTIVATE *click = (NMITEMACTIVATE *)lParam;
            if (click->iItem >= 0 &&
                click->iItem == preclick_selected_index &&
                click->iItem == selected_word_index()) {
                if (has_highlight) {
                    highlight_clear();
                    ListView_SetItemState(g.hList, -1, 0, LVIS_SELECTED | LVIS_FOCUSED);
                    set_status(COL_MUTED, L"已取消该单词的高亮。");
                } else {
                    sync_highlight_with_selection();
                }
            }
            preclick_selected_index = -1;
            return 0;
        }
        if (nm->hwndFrom == g.hList && nm->code == LVN_ITEMCHANGED) {
            NMLISTVIEW *lv = (NMLISTVIEW *)lParam;
            if ((lv->uChanged & LVIF_STATE) != 0 &&
                ((lv->uOldState ^ lv->uNewState) & LVIS_SELECTED) != 0) {
                sync_highlight_with_selection();
            }
        }
        return 0;
    }
    case WM_TIMER:
        if (wParam == IDT_ANALYZE) {
            KillTimer(hwnd, IDT_ANALYZE);
            if (analyze_now()) {
                set_status(COL_SUCCESS, L"分析完成。");
            }
        }
        return 0;
    case WM_DROPFILES:
        do_drop_files((HDROP)wParam);
        return 0;
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        KillTimer(hwnd, IDT_ANALYZE);
        doc_free(&g.doc);
        text_stats_free(&g.stats);
        wl_free(&g.words);
        free(highlight_ranges);
        highlight_ranges = NULL;
        highlight_cap = 0;
        has_highlight = 0;
        PostQuitMessage(0);
        return 0;
    default:
        return DefWindowProcW(hwnd, msg, wParam, lParam);
    }
}

/* Win10 1809+ 的 GDI 缩放：保持逻辑布局不变，让 GDI 文本在系统 DPI 缩放下按
 * 高分辨率绘制，避免 DPI 非感知窗口被位图拉伸后文字发虚。 */
typedef BOOL (WINAPI *DpiAwarenessContextFn)(HANDLE);

static void enable_gdi_scaling(void)
{
    HMODULE user32 = GetModuleHandleW(L"user32.dll");
    FARPROC proc = NULL;

    if (user32 != NULL) {
        proc = GetProcAddress(user32, "SetProcessDpiAwarenessContext");
    }
    if (proc != NULL) {
        union {
            FARPROC proc;
            DpiAwarenessContextFn fn;
        } call;
        call.proc = proc;
        /* DPI_AWARENESS_CONTEXT_UNAWARE_GDISCALED = (DPI_AWARENESS_CONTEXT)-5 */
        call.fn((HANDLE)(INT_PTR)-5);
    }
}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE hPrevInstance, PWSTR lpCmdLine, int nShowCmd)
{
    WNDCLASSEXW wc;
    RECT rc;
    MSG msg;
    HWND hwnd;

    (void)hPrevInstance;
    (void)lpCmdLine;
    enable_gdi_scaling();
    memset(&g, 0, sizeof(g));
    g.hinst = hInstance;
    g.brBg = CreateSolidBrush(COL_BG);
    g.brCard = CreateSolidBrush(COL_CARD);
    g.brInput = CreateSolidBrush(COL_INPUT);

    g.fTitle = make_font(26, FW_BOLD, L"Microsoft YaHei UI");
    g.fHeading = make_font(18, FW_BOLD, L"Microsoft YaHei UI");
    g.fBody = make_font(16, FW_NORMAL, L"Microsoft YaHei UI");
    g.fSmall = make_font(14, FW_NORMAL, L"Microsoft YaHei UI");
    g.fTiny = make_font(13, FW_NORMAL, L"Microsoft YaHei UI");
    g.fMetric = make_font(28, FW_BOLD, L"Microsoft YaHei UI");
    g.fMono = make_font(16, FW_NORMAL, L"Consolas");
    g.fButton = make_font(15, FW_NORMAL, L"Microsoft YaHei UI");
    g.fEdit = make_font(17, FW_NORMAL, L"Microsoft YaHei UI");
    g.fileName[0] = L'\0';
    wcscpy(g.fileName, L"手动输入");
    wcscpy(g.status, L"就绪");
    g.statusColor = COL_MUTED;

    doc_init(&g.doc);
    text_stats_init(&g.stats);
    wl_init(&g.words);

    if (LoadLibraryW(L"Msftedit.dll") == NULL) {
        MessageBoxW(NULL, L"无法加载 Windows 自带 RichEdit 控件（Msftedit.dll），图形界面无法启动。",
                    L"单词统计与单词表管理系统", MB_OK | MB_ICONERROR);
        return 1;
    }
    if (!gui_register_dialogs(hInstance)) {
        MessageBoxW(NULL, L"窗口类注册失败。", L"单词统计与单词表管理系统",
                    MB_OK | MB_ICONERROR);
        return 1;
    }

    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.lpfnWndProc = main_wnd_proc;
    wc.hInstance = hInstance;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hIcon = LoadIconW(NULL, IDI_APPLICATION);
    wc.hIconSm = LoadIconW(NULL, IDI_APPLICATION);
    wc.hbrBackground = g.brBg;
    wc.lpszClassName = GUI_CLASS_MAIN;
    if (!RegisterClassExW(&wc)) {
        MessageBoxW(NULL, L"主窗口类注册失败。", L"单词统计与单词表管理系统",
                    MB_OK | MB_ICONERROR);
        return 1;
    }

    rc.left = 0; rc.top = 0; rc.right = 1180; rc.bottom = 760;
    AdjustWindowRectEx(&rc, WS_OVERLAPPEDWINDOW, FALSE, 0);
    hwnd = CreateWindowExW(0, GUI_CLASS_MAIN, L"单词统计与单词表管理系统",
                           WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN | WS_VISIBLE,
                           CW_USEDEFAULT, CW_USEDEFAULT, rc.right - rc.left, rc.bottom - rc.top,
                           NULL, NULL, hInstance, NULL);
    if (hwnd == NULL) {
        return 1;
    }
    ShowWindow(hwnd, nShowCmd);
    UpdateWindow(hwnd);

    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN) {
            BOOL ctrl = (GetKeyState(VK_CONTROL) & 0x8000) != 0;
            if (ctrl && (msg.wParam == 'O' || msg.wParam == 'o')) {
                do_open_file();
                continue;
            }
            if (ctrl && (msg.wParam == 'S' || msg.wParam == 's')) {
                do_save_converted();
                continue;
            }
            if ((ctrl && msg.wParam == VK_RETURN) || msg.wParam == VK_F5) {
                KillTimer(hwnd, IDT_ANALYZE);
                if (analyze_now()) {
                    set_status(COL_SUCCESS, L"分析完成。");
                }
                continue;
            }
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}
