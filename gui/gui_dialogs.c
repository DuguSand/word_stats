/*
 * gui_dialogs.c —— 图形界面的模态对话框
 *   单词增加/修改、逐行明细
 */
#include "gui.h"

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#define IDC_WORD_EDIT       1201
#define IDC_COUNT_EDIT      1202
#define IDC_LINES_LIST      1221
#define IDC_LINES_CLOSE     1222

static wchar_t *d_utf8_to_wide(const char *s)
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

static char *d_wide_to_utf8(const wchar_t *w)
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

static HWND d_create_font_control(HWND parent, const wchar_t *cls, const wchar_t *text,
                                  DWORD style, DWORD exstyle, int x, int y, int w, int h,
                                  int id, HFONT font)
{
    HWND hwnd = CreateWindowExW(exstyle, cls, text, style | WS_CHILD | WS_VISIBLE,
                                x, y, w, h, parent, (HMENU)(INT_PTR)id, g.hinst, NULL);
    if (hwnd != NULL && font != NULL) {
        SendMessageW(hwnd, WM_SETFONT, (WPARAM)font, TRUE);
    }
    return hwnd;
}

static void d_center_window(HWND hwnd, HWND owner, int width, int height)
{
    RECT ro;
    RECT rw;
    int x = 0;
    int y = 0;

    GetWindowRect(owner, &ro);
    GetWindowRect(hwnd, &rw);
    x = ro.left + (ro.right - ro.left - width) / 2;
    y = ro.top + (ro.bottom - ro.top - height) / 2;
    SetWindowPos(hwnd, HWND_TOP, x, y, 0, 0, SWP_NOSIZE | SWP_NOACTIVATE);
}

/* ======================================================================
 * 增加 / 修改单词
 * ====================================================================== */
typedef struct {
    int editing;
    wchar_t init_word[128];
    int init_count;
    WordInput result;
    int accepted;
    HWND hWord;
    HWND hCount;
} WordDlg;

static void word_dlg_apply(HWND hwnd, WordDlg *d)
{
    wchar_t wbuf[256];
    wchar_t cbuf[32];
    wchar_t *end = NULL;
    char *utf8 = NULL;
    char norm[MAX_WORD_LEN];
    long v;

    GetWindowTextW(d->hWord, wbuf, 255);
    utf8 = d_wide_to_utf8(wbuf);
    if (utf8 == NULL || !normalize_word(utf8, norm, sizeof(norm))) {
        free(utf8);
        MessageBoxW(hwnd, L"单词只能由英文字母组成，长度不超过 63。", L"输入无效",
                    MB_OK | MB_ICONWARNING);
        SetFocus(d->hWord);
        return;
    }
    free(utf8);

    GetWindowTextW(d->hCount, cbuf, 31);
    errno = 0;
    v = wcstol(cbuf, &end, 10);
    if (end == cbuf || end == NULL || *end != L'\0' || v < 1 || v > 1000000) {
        MessageBoxW(hwnd, L"次数应为 1~1000000 的整数。", L"输入无效",
                    MB_OK | MB_ICONWARNING);
        SetFocus(d->hCount);
        return;
    }

    memset(&d->result, 0, sizeof(d->result));
    memcpy(d->result.word, norm, strlen(norm) + 1);
    d->result.count = (int)v;
    d->accepted = 1;
    DestroyWindow(hwnd);
}

static LRESULT CALLBACK word_dlg_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    WordDlg *d = (WordDlg *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (msg) {
    case WM_CREATE: {
        CREATESTRUCTW *cs = (CREATESTRUCTW *)lParam;
        wchar_t cnt[32];

        d = (WordDlg *)cs->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)d);
        SetWindowTextW(hwnd, d->editing ? L"修改单词" : L"增加单词");

        d_create_font_control(hwnd, L"STATIC", L"单词（仅英文字母）：", 0, 0, 24, 22,
                              370, 22, 0, g.fBody);
        d->hWord = d_create_font_control(hwnd, L"EDIT", d->init_word,
            WS_TABSTOP | ES_AUTOHSCROLL, WS_EX_CLIENTEDGE, 24, 46, 370, 28,
            IDC_WORD_EDIT, g.fEdit);
        SendMessageW(d->hWord, EM_SETLIMITTEXT, 255, 0);
        d_create_font_control(hwnd, L"STATIC", L"出现次数（1~1000000）：", 0, 0, 24, 90,
                              300, 22, 0, g.fBody);
        swprintf(cnt, 32, L"%d", d->init_count > 0 ? d->init_count : 1);
        d->hCount = d_create_font_control(hwnd, L"EDIT", cnt,
            WS_TABSTOP | ES_AUTOHSCROLL, WS_EX_CLIENTEDGE, 24, 114, 140, 28,
            IDC_COUNT_EDIT, g.fEdit);
        SendMessageW(d->hCount, EM_SETLIMITTEXT, 20, 0);
        SendMessageW(d_create_font_control(hwnd, L"BUTTON", L"确定",
            WS_TABSTOP | BS_PUSHBUTTON, 0, 223, 164, 86, 30, IDOK, g.fButton),
            BM_SETSTYLE, BS_DEFPUSHBUTTON, TRUE);
        d_create_font_control(hwnd, L"BUTTON", L"取消", WS_TABSTOP | BS_PUSHBUTTON, 0,
                              315, 164, 86, 30, IDCANCEL, g.fButton);
        return 0;
    }
    case WM_CTLCOLORSTATIC:
    case WM_CTLCOLOREDIT: {
        HDC hdc = (HDC)wParam;
        SetTextColor(hdc, COL_TEXT);
        SetBkColor(hdc, COL_CARD);
        return (LRESULT)g.brCard;
    }
    case WM_COMMAND: {
        int id = LOWORD(wParam);
        if (id == IDOK) {
            if (d != NULL) {
                word_dlg_apply(hwnd, d);
            }
            return 0;
        }
        if (id == IDCANCEL) {
            DestroyWindow(hwnd);
            return 0;
        }
        break;
    }
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

int gui_dialog_word(HWND owner, int editing, const char *curWord, int curCount,
                    WordInput *out)
{
    WordDlg d;
    RECT rc = {0, 0, 440, 218};
    DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU;
    DWORD exstyle = WS_EX_DLGMODALFRAME;
    int cw;
    int ch;
    HWND hwnd;
    MSG msg;
    int accepted;

    memset(&d, 0, sizeof(d));
    d.editing = editing;
    d.init_count = curCount > 0 ? curCount : 1;
    if (curWord != NULL && curWord[0] != '\0') {
        wchar_t *w = d_utf8_to_wide(curWord);
        if (w != NULL) {
            wcsncpy(d.init_word, w, 127);
            d.init_word[127] = L'\0';
            free(w);
        }
    }
    AdjustWindowRectEx(&rc, style, FALSE, exstyle);
    cw = rc.right - rc.left;
    ch = rc.bottom - rc.top;
    hwnd = CreateWindowExW(exstyle, GUI_CLASS_WORD_DLG, editing ? L"修改单词" : L"增加单词",
                           style, 0, 0, cw, ch, owner, NULL, g.hinst, &d);
    if (hwnd == NULL) {
        return 0;
    }
    d_center_window(hwnd, owner, cw, ch);

    EnableWindow(owner, FALSE);
    ShowWindow(hwnd, SW_SHOW);
    SetForegroundWindow(hwnd);
    if (d.hWord != NULL) {
        SetFocus(d.hWord);
        SendMessageW(d.hWord, EM_SETSEL, 0, -1);
    }

    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_RETURN) {
            if (msg.hwnd == d.hWord || msg.hwnd == d.hCount) {
                SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(IDOK, BN_CLICKED),
                             (LPARAM)GetDlgItem(hwnd, IDOK));
                continue;
            }
        }
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
            SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(IDCANCEL, BN_CLICKED), 0);
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    EnableWindow(owner, TRUE);
    SetForegroundWindow(owner);
    accepted = d.accepted;
    if (accepted && out != NULL) {
        *out = d.result;
    }
    return accepted;
}

/* ======================================================================
 * 逐行明细
 * ====================================================================== */
typedef struct {
    const TextStats *st;
    HWND hList;
} LinesDlg;

static void lines_layout(HWND hwnd, LinesDlg *d)
{
    RECT rc;
    int w;
    int h;

    GetClientRect(hwnd, &rc);
    w = rc.right - rc.left;
    h = rc.bottom - rc.top;
    MoveWindow(d->hList, 16, 16, w - 32, h - 62, TRUE);
    MoveWindow(GetDlgItem(hwnd, IDC_LINES_CLOSE), w - 102, h - 40, 86, 28, TRUE);
}

static LRESULT CALLBACK lines_dlg_proc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
    LinesDlg *d = (LinesDlg *)GetWindowLongPtrW(hwnd, GWLP_USERDATA);

    switch (msg) {
    case WM_CREATE: {
        CREATESTRUCTW *cs = (CREATESTRUCTW *)lParam;
        HWND header;
        LVCOLUMNW col;
        int i;

        d = (LinesDlg *)cs->lpCreateParams;
        SetWindowLongPtrW(hwnd, GWLP_USERDATA, (LONG_PTR)d);
        SetWindowTextW(hwnd, L"逐行明细");
        d->hList = CreateWindowExW(0, WC_LISTVIEWW, L"",
            WS_CHILD | WS_VISIBLE | WS_TABSTOP | LVS_REPORT | LVS_SINGLESEL | LVS_NOSORTHEADER,
            16, 16, 840, 440, hwnd, (HMENU)(INT_PTR)IDC_LINES_LIST, g.hinst, NULL);
        ListView_SetExtendedListViewStyle(d->hList, LVS_EX_FULLROWSELECT | LVS_EX_DOUBLEBUFFER);
        SendMessageW(d->hList, WM_SETFONT, (WPARAM)g.fSmall, TRUE);

        memset(&col, 0, sizeof(col));
        col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_FMT;
        col.fmt = LVCFMT_LEFT;
        col.cx = 56; col.pszText = L"行号"; ListView_InsertColumn(d->hList, 0, &col);
        col.cx = 70; col.pszText = L"字符数"; ListView_InsertColumn(d->hList, 1, &col);
        col.cx = 64; col.pszText = L"大写"; ListView_InsertColumn(d->hList, 2, &col);
        col.cx = 64; col.pszText = L"小写"; ListView_InsertColumn(d->hList, 3, &col);
        col.cx = 64; col.pszText = L"单词数"; ListView_InsertColumn(d->hList, 4, &col);
        col.cx = 500; col.pszText = L"内容"; ListView_InsertColumn(d->hList, 5, &col);
        header = ListView_GetHeader(d->hList);
        if (header != NULL) {
            HFONT hf = g.fSmall;
            SendMessageW(header, WM_SETFONT, (WPARAM)hf, TRUE);
        }

        for (i = 0; i < d->st->line_count; i++) {
            const LineStat *ln = &d->st->lines[i];
            wchar_t b0[32], b1[32], b2[32], b3[32], b4[32];
            wchar_t *content;
            LVITEMW it;

            swprintf(b0, 32, L"%d", ln->line_no);
            swprintf(b1, 32, L"%ld", ln->char_count);
            swprintf(b2, 32, L"%d", ln->upper_cnt);
            swprintf(b3, 32, L"%d", ln->lower_cnt);
            swprintf(b4, 32, L"%d", ln->word_cnt);
            content = d_utf8_to_wide(ln->raw != NULL ? ln->raw : "");
            if (content == NULL) {
                content = (wchar_t *)calloc(1, sizeof(wchar_t));
            }
            if (content != NULL && wcslen(content) > 300) {
                content[300] = L'\0';
            }

            memset(&it, 0, sizeof(it));
            it.mask = LVIF_TEXT;
            it.iItem = i;
            it.pszText = b0;
            ListView_InsertItem(d->hList, &it);
            ListView_SetItemText(d->hList, i, 1, b1);
            ListView_SetItemText(d->hList, i, 2, b2);
            ListView_SetItemText(d->hList, i, 3, b3);
            ListView_SetItemText(d->hList, i, 4, b4);
            ListView_SetItemText(d->hList, i, 5, content != NULL ? content : L"");
            free(content);
        }

        d_create_font_control(hwnd, L"BUTTON", L"关闭", WS_TABSTOP | BS_PUSHBUTTON, 0,
                              750, 490, 86, 28, IDC_LINES_CLOSE, g.fButton);
        return 0;
    }
    case WM_SIZE:
        if (d != NULL) {
            lines_layout(hwnd, d);
        }
        return 0;
    case WM_CTLCOLORSTATIC:
        return (LRESULT)g.brCard;
    case WM_COMMAND:
        if (LOWORD(wParam) == IDC_LINES_CLOSE || LOWORD(wParam) == IDCANCEL) {
            DestroyWindow(hwnd);
            return 0;
        }
        break;
    case WM_CLOSE:
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    default:
        break;
    }
    return DefWindowProcW(hwnd, msg, wParam, lParam);
}

void gui_dialog_lines(HWND owner, const TextStats *st)
{
    LinesDlg d;
    RECT rc = {0, 0, 880, 540};
    DWORD style = WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_THICKFRAME;
    DWORD exstyle = WS_EX_DLGMODALFRAME;
    int cw;
    int ch;
    HWND hwnd;
    MSG msg;
    wchar_t title[64];

    swprintf(title, 64, L"逐行明细（%d 行）", st->line_count);
    memset(&d, 0, sizeof(d));
    d.st = st;
    AdjustWindowRectEx(&rc, style, FALSE, exstyle);
    cw = rc.right - rc.left;
    ch = rc.bottom - rc.top;
    hwnd = CreateWindowExW(exstyle, GUI_CLASS_LINES_DLG, title, style,
                           0, 0, cw, ch, owner, NULL, g.hinst, &d);
    if (hwnd == NULL) {
        return;
    }
    d_center_window(hwnd, owner, cw, ch);
    EnableWindow(owner, FALSE);
    ShowWindow(hwnd, SW_SHOW);
    SetForegroundWindow(hwnd);

    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE) {
            SendMessageW(hwnd, WM_COMMAND, MAKEWPARAM(IDC_LINES_CLOSE, BN_CLICKED), 0);
            continue;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    EnableWindow(owner, TRUE);
    SetForegroundWindow(owner);
}

int gui_register_dialogs(HINSTANCE hinst)
{
    WNDCLASSEXW wc;
    int ok = 1;

    ZeroMemory(&wc, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.style = CS_HREDRAW | CS_VREDRAW;
    wc.hInstance = hinst;
    wc.hCursor = LoadCursorW(NULL, IDC_ARROW);
    wc.hbrBackground = g.brCard;

    wc.lpfnWndProc = word_dlg_proc;
    wc.lpszClassName = GUI_CLASS_WORD_DLG;
    if (!RegisterClassExW(&wc)) {
        ok = 0;
    }
    wc.lpfnWndProc = lines_dlg_proc;
    wc.lpszClassName = GUI_CLASS_LINES_DLG;
    if (!RegisterClassExW(&wc)) {
        ok = 0;
    }
    return ok;
}
