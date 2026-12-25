#ifndef WORD_STATS_GUI_H
#define WORD_STATS_GUI_H

#ifndef UNICODE
#define UNICODE
#endif
#ifndef _UNICODE
#define _UNICODE
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif

#include <windows.h>
#include <commctrl.h>
#include <commdlg.h>
#include <shellapi.h>
#include "../word_stats.h"

#define GUI_CLASS_MAIN      L"WordStatsGuiMain"
#define GUI_CLASS_WORD_DLG  L"WordStatsGuiWordDlg"
#define GUI_CLASS_LINES_DLG L"WordStatsGuiLinesDlg"

enum {
    IDC_EDIT_MAIN = 1001,
    IDC_LIST_WORDS = 1002,
    IDC_COMBO_SORT = 1003,
    IDC_EDIT_SEARCH = 1004,
    IDC_BTN_OPEN = 1011,
    IDC_BTN_SAMPLE = 1012,
    IDC_BTN_CLEAR = 1013,
    IDC_BTN_CASE = 1014,
    IDC_BTN_LINES = 1015,
    IDC_BTN_SAVE = 1016,
    IDC_BTN_ADD = 1017,
    IDC_BTN_MODIFY = 1018,
    IDC_BTN_DELETE = 1019,
    IDC_BTN_REBUILD = 1020,
    IDC_BTN_SEARCH = 1021
};

#define IDT_ANALYZE 2001

#define COL_BG          RGB(243, 246, 250)
#define COL_CARD        RGB(255, 255, 255)
#define COL_INPUT       RGB(248, 250, 252)
#define COL_BORDER      RGB(218, 225, 234)
#define COL_TEXT        RGB(31, 41, 55)
#define COL_MUTED       RGB(79, 88, 102)
#define COL_ACCENT      RGB(37, 99, 235)
#define COL_ACCENT_DARK RGB(29, 78, 216)
#define COL_ACCENT_SOFT RGB(219, 234, 254)
#define COL_SUCCESS     RGB(21, 128, 61)
#define COL_DANGER      RGB(185, 28, 28)
#define COL_DANGER_BG   RGB(254, 242, 242)
#define COL_AMBER       RGB(180, 83, 9)
#define COL_HEADER_BG   RGB(30, 58, 138)

typedef struct {
    char word[MAX_WORD_LEN];
    int count;
} WordInput;

typedef struct {
    HINSTANCE hinst;
    HWND hwnd;
    HWND hEdit;
    HWND hList;
    HWND hSort;
    HWND hSearch;

    HFONT fTitle;
    HFONT fHeading;
    HFONT fBody;
    HFONT fSmall;
    HFONT fTiny;
    HFONT fMetric;
    HFONT fMono;
    HFONT fButton;
    HFONT fEdit;

    HBRUSH brBg;
    HBRUSH brCard;
    HBRUSH brInput;

    Document doc;
    TextStats stats;
    WordArray words;
    int hasData;
    int suppressChange;
    int fromFile;
    int case_toggled;
    wchar_t fileName[260];
    wchar_t status[300];
    COLORREF statusColor;
} GuiApp;

extern GuiApp g;

/* gui_dialogs.c */
int gui_register_dialogs(HINSTANCE hinst);
int gui_dialog_word(HWND owner, int editing, const char *curWord, int curCount,
                    WordInput *out);
void gui_dialog_lines(HWND owner, const TextStats *st);

#endif /* WORD_STATS_GUI_H */
