/*
 * 环保知识竞赛问答系统 —— Win32 桌面版
 * 纯 C + Win32 API / 标准控件 / 与 quiz.c 共用 CSV 格式
 * 源码编码：UTF-8
 */
#define _WIN32_WINNT 0x0500
#define UNICODE
#define _UNICODE

#include <windows.h>
#include <commctrl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>

/* ============ 常量 ============ */
#define MAX_STEM      200
#define MAX_OPT       100
#define MAX_CATEGORY  30
#define MAX_NAME      30
#define MAX_DATE      12
#define QUIZ_NUM      10
#define SCORE_PER_Q   10
#define TIME_LIMIT    180
#define ADMIN_PWD     "GLY"
#define Q_FILE        "questions.csv"
#define S_FILE        "scores.csv"

#define WIN_W 1020
#define WIN_H 700
#define NAV_W 180

/* 配色（与 Web 版一致） */
#define C_GREEN_DEEP   RGB(27, 67, 50)
#define C_GREEN       RGB(45, 106, 79)
#define C_GREEN_MID   RGB(64, 145, 108)
#define C_GREEN_LIGHT RGB(216, 243, 220)
#define C_GREEN_PALE  RGB(247, 251, 248)
#define C_WHITE       RGB(255, 255, 255)
#define C_INK         RGB(31, 41, 51)
#define C_MUTED       RGB(107, 124, 118)
#define C_LINE        RGB(227, 236, 230)
#define C_DANGER      RGB(214, 69, 69)
#define C_DANGER_BG   RGB(253, 236, 236)
#define C_WARN        RGB(232, 163, 23)

/* 自绘按钮类型（存于 GWLP_USERDATA） */
#define BTN_PRIMARY   1
#define BTN_GHOST     2
#define BTN_OUTLINE   3
#define BTN_DANGER    4
#define BTN_NAV       5
#define BTN_OPTION    6

/* 控件 ID —— 导航 */
#define ID_NAV_HOME   1001
#define ID_NAV_ADMIN  1002
#define ID_NAV_QUIZ   1003
#define ID_NAV_RANK   1004
#define ID_NAV_DATA   1005
/* 首页 */
#define ID_HOME_PLAYER 1101
#define ID_HOME_ADMIN  1102
/* 登录 */
#define ID_LOGIN_PWD   1201
#define ID_LOGIN_BTN   1202
/* 题库 */
#define ID_Q_SEARCH    1301
#define ID_Q_ADD       1302
#define ID_Q_EDIT      1303
#define ID_Q_DEL       1304
#define ID_Q_REFRESH   1305
#define ID_Q_LIST      1306
#define ID_Q_STATUS    1307
/* 答题 */
#define ID_Z_NAME      1401
#define ID_Z_START     1402
#define ID_Z_PROGRESS  1403
#define ID_Z_BAR       1404
#define ID_Z_TIME      1405
#define ID_Z_STEM      1406
#define ID_Z_A         1407
#define ID_Z_B         1408
#define ID_Z_C         1409
#define ID_Z_D         1410
#define ID_Z_FEEDBACK  1411
#define ID_Z_NEXT      1412
/* 排名 */
#define ID_R_LIST      1501
#define ID_R_EXPORT    1502
/* 数据 */
#define ID_D_RELOAD    1601
#define ID_D_SAVE      1602
#define ID_D_CLEAR     1603
/* 题目编辑对话框 */
#define ID_ED_ID       2001
#define ID_ED_CAT      2002
#define ID_ED_STEM     2003
#define ID_ED_A        2004
#define ID_ED_B        2005
#define ID_ED_C        2006
#define ID_ED_D        2007
#define ID_ED_ANS      2008
#define ID_ED_OK       2009
#define ID_ED_CANCEL   2010

/* ============ 数据结构 ============ */
typedef struct Question {
    int  id;
    char stem[MAX_STEM];
    char options[4][MAX_OPT];
    char answer;
    char category[MAX_CATEGORY];
    struct Question *next;
} Question;

typedef struct Score {
    char name[MAX_NAME];
    int  score;
    int  correct;
    int  total;
    int  duration;
    char date[MAX_DATE];
    struct Score *next;
} Score;

/* ============ 全局变量 ============ */
static Question *g_questions = NULL;
static Score    *g_scores    = NULL;
static HINSTANCE g_hInst;
static HWND g_hwnd;
static HWND g_panelHome, g_panelLogin, g_panelAdmin, g_panelQuiz, g_panelRank, g_panelData;
static HFONT g_font, g_fontBig, g_fontSmall, g_fontTitle;
static HBRUSH g_hGreenBrush, g_hBgBrush, g_hPaleBrush;
static HBITMAP g_hLogo = NULL;
static int g_activeNav = ID_NAV_HOME;
static int g_optSelected = -1;   /* 本题已选选项 0~3，-1 未选 */
static int g_optCorrect  = -1;   /* 本题正确答案 0~3 */

/* 答题状态 */
static int  g_inQuiz = 0, g_qIndex = 0, g_qCount = 0, g_correct = 0;
static int  g_left = TIME_LIMIT, g_totalUsed = 0, g_answered = 1;
static int  g_sel[QUIZ_NUM];
static char g_playerName[MAX_NAME];

/* 编辑对话框状态 */
static int g_dlgDone, g_dlgOK, g_dlgNew;
static Question *g_dlgQ;
static HWND g_dlgWnd;

/* ============ 函数前置声明 ============ */
static wchar_t *u8(const char *s);
static char *toU8(const wchar_t *s);
static int parseCSVLine(char *line, char fields[][MAX_STEM], int maxFields);
static Question *loadQuestions(void);
static int saveQuestions(Question *head);
static Score *loadScores(void);
static int saveScores(Score *head);
static Question *findById(Question *head, int id);
static void freeAll(void);
static void randomSelect(int sel[], int n);
static HWND mk(HWND parent, const wchar_t *cls, const wchar_t *text, DWORD style,
               int x, int y, int w, int h, int id, HFONT font);
static int  btnTypeById(int id);
static void drawButton(DRAWITEMSTRUCT *di);
static void lvColumn(HWND lv, int idx, const wchar_t *name, int width);
static void lvSet(HWND lv, int row, int col, const wchar_t *text);
static void showPanel(HWND panel);
static void refreshHome(void);
static void refreshQuestions(void);
static void refreshRank(void);
static void showQuestion(void);
static void answerQuestion(char ans, int timeout);
static void nextQuestion(void);
static void finishQuiz(void);
static void editQuestionDialog(Question *q, int isNew);
static LRESULT CALLBACK WndProc(HWND, UINT, WPARAM, LPARAM);
static LRESULT CALLBACK PanelProc(HWND, UINT, WPARAM, LPARAM);
static LRESULT CALLBACK LogoProc(HWND, UINT, WPARAM, LPARAM);
static LRESULT CALLBACK DlgProc(HWND, UINT, WPARAM, LPARAM);
static LRESULT CALLBACK EditProc(HWND, UINT, WPARAM, LPARAM);

/* ============ 字符串编码转换 ============ */
static wchar_t *u8(const char *s){
    static wchar_t bufs[16][2048];
    static int k = 0;
    wchar_t *b = bufs[k++ % 16];
    if(!s || !*s){ b[0] = L'\0'; return b; }
    MultiByteToWideChar(CP_UTF8, 0, s, -1, b, 2048);
    return b;
}
static char *toU8(const wchar_t *s){
    static char bufs[16][4096];
    static int k = 0;
    char *b = bufs[k++ % 16];
    if(!s || !*s){ b[0] = '\0'; return b; }
    WideCharToMultiByte(CP_UTF8, 0, s, -1, b, 4096, NULL, NULL);
    return b;
}

/* ============ CSV 存储（与 quiz.c 完全一致） ============ */
static int parseCSVLine(char *line, char fields[][MAX_STEM], int maxFields){
    int inQuote = 0, idx = 0, k = 0, i;
    for(i = 0; line[i] != '\0'; i++)
        if(line[i] == '\n' || line[i] == '\r'){ line[i] = '\0'; break; }
    for(i = 0; line[i] != '\0' && idx < maxFields; i++){
        char c = line[i];
        if(c == '"') inQuote = !inQuote;
        else if(c == ',' && !inQuote){ fields[idx][k] = '\0'; idx++; k = 0; }
        else { if(k < MAX_STEM - 1) fields[idx][k++] = c; }
    }
    if(idx < maxFields){ fields[idx][k] = '\0'; idx++; }
    return idx;
}
static Question *loadQuestions(void){
    FILE *fp = fopen(Q_FILE, "r");
    Question *head = NULL, *tail = NULL, *q;
    char line[1024], fields[8][MAX_STEM];
    int n, i;
    if(!fp) return NULL;
    if(fgets(line, sizeof(line), fp) == NULL){ fclose(fp); return NULL; }
    while(fgets(line, sizeof(line), fp) != NULL){
        n = parseCSVLine(line, fields, 8);
        if(n < 8) continue;
        q = (Question*)malloc(sizeof(Question));
        if(!q) continue;
        q->id = atoi(fields[0]);
        strcpy(q->stem, fields[1]);
        for(i = 0; i < 4; i++) strcpy(q->options[i], fields[2 + i]);
        q->answer = fields[6][0];
        strcpy(q->category, fields[7]);
        q->next = NULL;
        if(!head) head = tail = q;
        else { tail->next = q; tail = q; }
    }
    fclose(fp);
    return head;
}
static int saveQuestions(Question *head){
    FILE *fp = fopen(Q_FILE, "w");
    Question *p;
    if(!fp) return 0;
    fprintf(fp, "题号,题干,选项A,选项B,选项C,选项D,答案,类别\n");
    for(p = head; p; p = p->next)
        fprintf(fp, "%d,\"%s\",\"%s\",\"%s\",\"%s\",\"%s\",%c,%s\n",
                p->id, p->stem, p->options[0], p->options[1],
                p->options[2], p->options[3], p->answer, p->category);
    fclose(fp);
    return 1;
}
static Score *loadScores(void){
    FILE *fp = fopen(S_FILE, "r");
    Score *head = NULL, *tail = NULL, *s;
    char line[1024], fields[6][MAX_STEM];
    int n;
    if(!fp) return NULL;
    if(fgets(line, sizeof(line), fp) == NULL){ fclose(fp); return NULL; }
    while(fgets(line, sizeof(line), fp) != NULL){
        n = parseCSVLine(line, fields, 6);
        if(n < 6) continue;
        s = (Score*)malloc(sizeof(Score));
        if(!s) continue;
        strcpy(s->name, fields[0]);
        s->score = atoi(fields[1]); s->correct = atoi(fields[2]);
        s->total = atoi(fields[3]); s->duration = atoi(fields[4]);
        strcpy(s->date, fields[5]);
        s->next = NULL;
        if(!head) head = tail = s;
        else { tail->next = s; tail = s; }
    }
    fclose(fp);
    return head;
}
static int saveScores(Score *head){
    FILE *fp = fopen(S_FILE, "w");
    Score *p;
    if(!fp) return 0;
    fprintf(fp, "姓名,得分,答对数,总题数,用时(秒),答题日期\n");
    for(p = head; p; p = p->next)
        fprintf(fp, "%s,%d,%d,%d,%d,%s\n",
                p->name, p->score, p->correct, p->total, p->duration, p->date);
    fclose(fp);
    return 1;
}
static Question *findById(Question *head, int id){
    Question *p;
    for(p = head; p; p = p->next) if(p->id == id) return p;
    return NULL;
}
static void freeAll(void){
    Question *q; Score *s;
    while(g_questions){ q = g_questions->next; free(g_questions); g_questions = q; }
    while(g_scores){ s = g_scores->next; free(g_scores); g_scores = s; }
}
static void randomSelect(int sel[], int n){
    int count = 0, i, j, t;
    int *idx;
    Question *p;
    for(p = g_questions; p; p = p->next) count++;
    if(count == 0) return;
    idx = (int*)malloc(sizeof(int) * count);
    if(!idx) return;
    for(i = 0; i < count; i++) idx[i] = i;
    for(i = count - 1; i > 0; i--){
        j = rand() % (i + 1);
        t = idx[i]; idx[i] = idx[j]; idx[j] = t;
    }
    for(i = 0; i < n && i < count; i++) sel[i] = idx[i];
    free(idx);
}

/* ============ 控件辅助 ============ */
static HWND mk(HWND parent, const wchar_t *cls, const wchar_t *text, DWORD style,
               int x, int y, int w, int h, int id, HFONT font){
    HWND hw;
    if(wcscmp(cls, L"BUTTON") == 0 && id != 0){
        /* 统一改为自绘按钮，类型写入 USERDATA，由 drawButton 美化 */
        style = (style & ~BS_TYPEMASK) | BS_OWNERDRAW;
    }
    hw = CreateWindowExW(0, cls, text, WS_CHILD | WS_VISIBLE | style,
                         x, y, w, h, parent, (HMENU)(INT_PTR)id, g_hInst, NULL);
    if(hw){
        if(font) SendMessageW(hw, WM_SETFONT, (WPARAM)font, TRUE);
        if(wcscmp(cls, L"BUTTON") == 0 && id != 0)
            SetWindowLongPtrW(hw, GWLP_USERDATA, (LONG_PTR)btnTypeById(id));
    }
    return hw;
}
/* 按控件 ID 推断按钮视觉类型 */
static int btnTypeById(int id){
    if(id >= ID_NAV_HOME && id <= ID_NAV_DATA) return BTN_NAV;
    if(id == ID_HOME_PLAYER || id == ID_HOME_ADMIN || id == ID_LOGIN_BTN ||
       id == ID_Z_START || id == ID_Z_NEXT || id == ID_ED_OK) return BTN_PRIMARY;
    if(id == ID_Q_ADD || id == ID_Q_EDIT || id == ID_Q_REFRESH ||
       id == ID_R_EXPORT || id == ID_D_RELOAD || id == ID_D_SAVE ||
       id == ID_ED_CANCEL) return BTN_GHOST;
    if(id == ID_Q_DEL || id == ID_D_CLEAR) return BTN_DANGER;
    if(id >= ID_Z_A && id <= ID_Z_D) return BTN_OPTION;
    return BTN_OUTLINE;
}
/* 圆角矩形自绘按钮 */
static void drawButton(DRAWITEMSTRUCT *di){
    int type = (int)GetWindowLongPtrW(di->hwndItem, GWLP_USERDATA);
    int id = di->CtlID;
    HDC dc = di->hDC;
    RECT rc = di->rcItem;
    wchar_t text[256];
    COLORREF bg, fg, border;
    int radius = 8;
    BOOL hover = (di->itemState & ODS_HOTLIGHT) && !(di->itemState & ODS_DISABLED);
    BOOL pressed = (di->itemState & ODS_SELECTED) && !(di->itemState & ODS_DISABLED);
    BOOL disabled = (di->itemState & ODS_DISABLED);

    GetWindowTextW(di->hwndItem, text, 256);

    /* 默认配色 */
    bg = C_WHITE; fg = C_INK; border = C_LINE;
    switch(type){
    case BTN_NAV:
        if(id == g_activeNav){ bg = C_GREEN_MID; fg = C_WHITE; border = C_GREEN_MID; }
        else if(hover){ bg = C_GREEN; fg = C_WHITE; border = C_GREEN; }
        else { bg = C_GREEN; fg = C_WHITE; border = C_GREEN; }
        radius = 0;   /* 导航为整块区域 */
        break;
    case BTN_PRIMARY:
        bg = pressed ? C_GREEN_DEEP : (hover ? C_GREEN_MID : C_GREEN);
        fg = C_WHITE; border = bg;
        break;
    case BTN_GHOST:
        bg = pressed ? C_GREEN_LIGHT : (hover ? C_GREEN_PALE : C_GREEN_LIGHT);
        fg = C_GREEN_DEEP; border = C_GREEN_LIGHT;
        break;
    case BTN_DANGER:
        bg = pressed ? C_DANGER : (hover ? C_DANGER_BG : C_DANGER_BG);
        fg = disabled ? C_MUTED : C_DANGER; border = C_DANGER_BG;
        break;
    case BTN_OPTION:{
        int opt = id - ID_Z_A;
        bg = C_WHITE; fg = C_INK; border = C_LINE;
        if(opt == g_optCorrect){ bg = RGB(232,246,236); fg = C_GREEN_DEEP; border = C_GREEN_MID; }
        else if(opt == g_optSelected){ bg = C_DANGER_BG; fg = C_DANGER; border = C_DANGER; }
        else if(hover){ bg = C_GREEN_PALE; border = C_GREEN_MID; }
        radius = 12;
        break;
    }
    default:
        bg = pressed ? C_GREEN_PALE : C_WHITE; fg = C_INK; border = C_LINE;
        break;
    }
    if(disabled && type != BTN_OPTION){ bg = RGB(240,243,241); fg = C_MUTED; border = C_LINE; }

    /* 绘制填充 + 边框 */
    {
        HBRUSH br = CreateSolidBrush(bg);
        HPEN pen = CreatePen(PS_SOLID, 1, border);
        HBRUSH oldBr = (HBRUSH)SelectObject(dc, br);
        HPEN oldPen = (HPEN)SelectObject(dc, pen);
        RoundRect(dc, rc.left, rc.top, rc.right, rc.bottom, radius, radius);
        SelectObject(dc, oldBr); SelectObject(dc, oldPen);
        DeleteObject(br); DeleteObject(pen);
    }
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, fg);
    SelectObject(dc, (HFONT)SendMessageW(di->hwndItem, WM_GETFONT, 0, 0));

    /* 导航按钮左对齐留白，其余居中 */
    if(type == BTN_NAV){
        rc.left += 18;
        DrawTextW(dc, text, -1, &rc, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        /* 选中项左侧高亮条 */
        if(id == g_activeNav){
            RECT bar = di->rcItem;
            bar.right = bar.left + 4;
            HBRUSH br = CreateSolidBrush(C_WARN);
            FillRect(dc, &bar, br);
            DeleteObject(br);
        }
    }else{
        DrawTextW(dc, text, -1, &rc, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
    }
}
static void lvColumn(HWND lv, int idx, const wchar_t *name, int width){
    LVCOLUMNW col;
    ZeroMemory(&col, sizeof(col));
    col.mask = LVCF_TEXT | LVCF_WIDTH | LVCF_SUBITEM;
    col.pszText = (LPWSTR)name;
    col.cx = width;
    col.iSubItem = idx;
    SendMessageW(lv, LVM_INSERTCOLUMNW, idx, (LPARAM)&col);
}
static void lvSet(HWND lv, int row, int col, const wchar_t *text){
    LVITEMW it;
    ZeroMemory(&it, sizeof(it));
    it.mask = LVIF_TEXT;
    it.iItem = row;
    it.iSubItem = col;
    it.pszText = (LPWSTR)text;
    if(col == 0) SendMessageW(lv, LVM_INSERTITEMW, 0, (LPARAM)&it);
    else SendMessageW(lv, LVM_SETITEMTEXTW, row, (LPARAM)&it);
}
static void showPanel(HWND panel){
    HWND panels[] = { g_panelHome, g_panelLogin, g_panelAdmin,
                      g_panelQuiz, g_panelRank, g_panelData };
    int ids[] = { ID_NAV_HOME, ID_NAV_ADMIN, ID_NAV_ADMIN,
                  ID_NAV_QUIZ, ID_NAV_RANK, ID_NAV_DATA };
    int i;
    for(i = 0; i < 6; i++) ShowWindow(panels[i], panels[i] == panel ? SW_SHOW : SW_HIDE);
    for(i = 0; i < 6; i++) if(panels[i] == panel){ g_activeNav = ids[i]; break; }
    /* 重绘导航按钮以更新高亮 */
    for(i = ID_NAV_HOME; i <= ID_NAV_DATA; i++){
        HWND b = GetDlgItem(g_hwnd, i);
        if(b) InvalidateRect(b, NULL, TRUE);
    }
}

/* ============ 各面板刷新 ============ */
static int countQuestions(void){ int n = 0; Question *p; for(p = g_questions; p; p = p->next) n++; return n; }
static int countScores(void){ int n = 0; Score *s; for(s = g_scores; s; s = s->next) n++; return n; }
static void refreshHome(void){
    wchar_t buf[256];
    int cats = 0, i;
    Question *p;
    char seen[64][MAX_CATEGORY];
    for(p = g_questions; p; p = p->next){
        int found = 0;
        for(i = 0; i < cats; i++) if(strcmp(seen[i], p->category) == 0){ found = 1; break; }
        if(!found && cats < 64) strcpy(seen[cats++], p->category);
    }
    swprintf(buf, 256, L"题库题目：%d 道      知识分类：%d 类      成绩记录：%d 条      每题限时：%d 分钟",
             countQuestions(), cats, countScores(), TIME_LIMIT / 60);
    SetDlgItemTextW(g_panelHome, 1701, buf);
}

static void refreshQuestions(void){
    HWND lv = GetDlgItem(g_panelAdmin, ID_Q_LIST);
    wchar_t buf[32];
    Question *p;
    int row = 0, n = 0;
    wchar_t kw[128] = L"";
    char ansbuf[2];
    GetDlgItemTextW(g_panelAdmin, ID_Q_SEARCH, kw, 128);
    SendMessageW(lv, LVM_DELETEALLITEMS, 0, 0);
    for(p = g_questions; p; p = p->next){
        wchar_t idbuf[32];
        swprintf(idbuf, 32, L"%d", p->id);
        if(kw[0] && !wcsstr(u8(p->stem), kw) && !wcsstr(u8(p->category), kw)
           && !wcsstr(idbuf, kw)) continue;
        swprintf(buf, 32, L"%d", p->id); lvSet(lv, row, 0, buf);
        lvSet(lv, row, 1, u8(p->stem));
        lvSet(lv, row, 2, u8(p->options[0]));
        lvSet(lv, row, 3, u8(p->options[1]));
        lvSet(lv, row, 4, u8(p->options[2]));
        lvSet(lv, row, 5, u8(p->options[3]));
        ansbuf[0] = p->answer; ansbuf[1] = '\0';
        lvSet(lv, row, 6, u8(ansbuf));
        lvSet(lv, row, 7, u8(p->category));
        row++; n++;
    }
    swprintf(buf, 32, L"共 %d 道题", n);
    SetDlgItemTextW(g_panelAdmin, ID_Q_STATUS, buf);
}
static void refreshRank(void){
    HWND lv = GetDlgItem(g_panelRank, ID_R_LIST);
    Score *arr[512], *p, *tmp;
    int n = 0, i, j, rank = 0, prev = -1;
    wchar_t buf[64];
    for(p = g_scores; p && n < 512; p = p->next) arr[n++] = p;
    for(i = 0; i < n; i++) for(j = i + 1; j < n; j++)
        if(arr[i]->score < arr[j]->score){ tmp = arr[i]; arr[i] = arr[j]; arr[j] = tmp; }
    SendMessageW(lv, LVM_DELETEALLITEMS, 0, 0);
    for(i = 0; i < n; i++){
        if(i == 0 || arr[i]->score != prev) rank = i + 1;
        prev = arr[i]->score;
        swprintf(buf, 64, L"%d", rank); lvSet(lv, i, 0, buf);
        lvSet(lv, i, 1, u8(arr[i]->name));
        swprintf(buf, 64, L"%d", arr[i]->score); lvSet(lv, i, 2, buf);
        swprintf(buf, 64, L"%d/%d", arr[i]->correct, arr[i]->total); lvSet(lv, i, 3, buf);
        swprintf(buf, 64, L"%d", arr[i]->duration); lvSet(lv, i, 4, buf);
        lvSet(lv, i, 5, u8(arr[i]->date));
    }
}

/* ============ 答题流程 ============ */
static void showQuestion(void){
    Question *p;
    wchar_t buf[512];
    int i;
    if(!g_inQuiz || g_qIndex >= g_qCount) return;
    p = NULL;
    for(i = 0, p = g_questions; p && i < g_sel[g_qIndex]; p = p->next, i++);
    if(!p) return;
    g_left = TIME_LIMIT; g_answered = 0;
    g_optSelected = -1; g_optCorrect = -1;
    swprintf(buf, 512, L"第 %d / %d 题    题号 %d    分类：%s",
             g_qIndex + 1, g_qCount, p->id, u8(p->category));
    SetDlgItemTextW(g_panelQuiz, ID_Z_PROGRESS, buf);
    swprintf(buf, 512, L"%s", u8(p->stem));
    SetDlgItemTextW(g_panelQuiz, ID_Z_STEM, buf);
    SetDlgItemTextW(g_panelQuiz, ID_Z_FEEDBACK, L"");
    SetDlgItemTextW(g_panelQuiz, ID_Z_A, u8(p->options[0]));
    SetDlgItemTextW(g_panelQuiz, ID_Z_B, u8(p->options[1]));
    SetDlgItemTextW(g_panelQuiz, ID_Z_C, u8(p->options[2]));
    SetDlgItemTextW(g_panelQuiz, ID_Z_D, u8(p->options[3]));
    EnableWindow(GetDlgItem(g_panelQuiz, ID_Z_A), strcmp(p->options[0], "—") != 0);
    EnableWindow(GetDlgItem(g_panelQuiz, ID_Z_B), strcmp(p->options[1], "—") != 0);
    EnableWindow(GetDlgItem(g_panelQuiz, ID_Z_C), strcmp(p->options[2], "—") != 0);
    EnableWindow(GetDlgItem(g_panelQuiz, ID_Z_D), strcmp(p->options[3], "—") != 0);
    EnableWindow(GetDlgItem(g_panelQuiz, ID_Z_NEXT), FALSE);
    SendMessageW(GetDlgItem(g_panelQuiz, ID_Z_BAR), PBM_SETPOS, 100, 0);
    swprintf(buf, 64, L"剩余 %d 秒", g_left);
    SetDlgItemTextW(g_panelQuiz, ID_Z_TIME, buf);
    for(i = 0; i < 4; i++) InvalidateRect(GetDlgItem(g_panelQuiz, ID_Z_A + i), NULL, TRUE);
}
static void answerQuestion(char ans, int timeout){
    Question *p = NULL;
    wchar_t buf[512];
    int i, used;
    if(g_answered) return;
    g_answered = 1;
    for(i = 0, p = g_questions; p && i < g_sel[g_qIndex]; p = p->next, i++);
    if(!p) return;
    used = TIME_LIMIT - g_left; if(used < 1) used = 1;
    g_totalUsed += used;
    if(!timeout && ans == p->answer) g_correct++;
    if(timeout)
        swprintf(buf, 512, L"本题超时，自动判错。正确答案：%c    本题用时 %d 秒", p->answer, used);
    else if(ans == p->answer)
        swprintf(buf, 512, L"回答正确！本题用时 %d 秒", used);
    else
        swprintf(buf, 512, L"回答错误，正确答案是 %c。本题用时 %d 秒", p->answer, used);
    SetDlgItemTextW(g_panelQuiz, ID_Z_FEEDBACK, buf);
    EnableWindow(GetDlgItem(g_panelQuiz, ID_Z_NEXT), TRUE);
    /* 设置对错配色状态并刷新四个选项 */
    g_optCorrect = p->answer >= 'A' && p->answer <= 'D' ? p->answer - 'A' : -1;
    if(!timeout && ans >= 'A' && ans <= 'D') g_optSelected = ans - 'A';
    EnableWindow(GetDlgItem(g_panelQuiz, ID_Z_A), FALSE);
    EnableWindow(GetDlgItem(g_panelQuiz, ID_Z_B), FALSE);
    EnableWindow(GetDlgItem(g_panelQuiz, ID_Z_C), FALSE);
    EnableWindow(GetDlgItem(g_panelQuiz, ID_Z_D), FALSE);
    for(i = 0; i < 4; i++) InvalidateRect(GetDlgItem(g_panelQuiz, ID_Z_A + i), NULL, TRUE);
}
static void nextQuestion(void){
    if(!g_inQuiz) return;
    if(g_qIndex < g_qCount - 1){ g_qIndex++; showQuestion(); }
    else finishQuiz();
}
static void finishQuiz(void){
    wchar_t buf[512];
    int score = g_correct * SCORE_PER_Q;
    int yes;
    KillTimer(g_hwnd, 1);
    g_inQuiz = 0;
    EnableWindow(GetDlgItem(g_panelQuiz, ID_Z_START), TRUE);
    EnableWindow(GetDlgItem(g_panelQuiz, ID_Z_NAME), TRUE);
    swprintf(buf, 512, L"答题结束！\n\n选手：%s\n答对：%d / %d\n得分：%d 分\n总用时：%d 秒\n\n是否保存成绩？",
             u8(g_playerName), g_correct, g_qCount, score, g_totalUsed);
    yes = MessageBoxW(g_hwnd, buf, L"答题结果", MB_YESNO | MB_ICONINFORMATION);
    if(yes == IDYES){
        Score *s = (Score*)malloc(sizeof(Score));
        time_t t; struct tm *lt;
        if(s){
            strcpy(s->name, g_playerName);
            s->score = score; s->correct = g_correct; s->total = g_qCount;
            s->duration = g_totalUsed;
            t = time(NULL); lt = localtime(&t);
            strftime(s->date, MAX_DATE, "%Y-%m-%d", lt);
            s->next = g_scores; g_scores = s;
            saveScores(g_scores);
            refreshRank();
        }
    }
    showPanel(g_panelHome);
    refreshHome();
}

/* ============ 题目编辑对话框 ============ */
static void editQuestionDialog(Question *q, int isNew){
    RECT rc;
    MSG msg;
    HWND cb;
    int x, y;
    g_dlgQ = q; g_dlgNew = isNew; g_dlgDone = 0; g_dlgOK = 0;
    GetWindowRect(g_hwnd, &rc);
    x = rc.left + (WIN_W - 640) / 2;
    y = rc.top + (WIN_H - 520) / 2;
    g_dlgWnd = CreateWindowExW(WS_EX_DLGMODALFRAME, L"QuizDlg",
        isNew ? L"添加题目" : L"编辑题目",
        WS_POPUP | WS_CAPTION | WS_SYSMENU | WS_BORDER,
        x, y, 640, 520, g_hwnd, NULL, g_hInst, NULL);
    if(!g_dlgWnd) return;
    mk(g_dlgWnd, L"STATIC", L"题号", 0, 40, 30, 60, 24, 0, g_font);
    mk(g_dlgWnd, L"STATIC", L"类别", 0, 360, 30, 60, 24, 0, g_font);
    mk(g_dlgWnd, L"EDIT", L"", WS_BORDER | WS_TABSTOP, 100, 26, 160, 28, ID_ED_ID, g_font);
    mk(g_dlgWnd, L"EDIT", L"", WS_BORDER | WS_TABSTOP, 420, 26, 180, 28, ID_ED_CAT, g_font);
    mk(g_dlgWnd, L"STATIC", L"题干", 0, 40, 72, 60, 24, 0, g_font);
    mk(g_dlgWnd, L"EDIT", L"", WS_BORDER | WS_TABSTOP | ES_MULTILINE | ES_AUTOVSCROLL,
       100, 68, 500, 80, ID_ED_STEM, g_font);
    mk(g_dlgWnd, L"STATIC", L"选项 A", 0, 40, 166, 60, 24, 0, g_font);
    mk(g_dlgWnd, L"EDIT", L"", WS_BORDER | WS_TABSTOP, 100, 162, 500, 26, ID_ED_A, g_font);
    mk(g_dlgWnd, L"STATIC", L"选项 B", 0, 40, 200, 60, 24, 0, g_font);
    mk(g_dlgWnd, L"EDIT", L"", WS_BORDER | WS_TABSTOP, 100, 196, 500, 26, ID_ED_B, g_font);
    mk(g_dlgWnd, L"STATIC", L"选项 C", 0, 40, 234, 60, 24, 0, g_font);
    mk(g_dlgWnd, L"EDIT", L"", WS_BORDER | WS_TABSTOP, 100, 230, 500, 26, ID_ED_C, g_font);
    mk(g_dlgWnd, L"STATIC", L"选项 D", 0, 40, 268, 60, 24, 0, g_font);
    mk(g_dlgWnd, L"EDIT", L"", WS_BORDER | WS_TABSTOP, 100, 264, 500, 26, ID_ED_D, g_font);
    mk(g_dlgWnd, L"STATIC", L"正确答案", 0, 40, 308, 80, 24, 0, g_font);
    cb = mk(g_dlgWnd, L"COMBOBOX", L"", WS_TABSTOP | CBS_DROPDOWNLIST | CBS_HASSTRINGS,
            120, 304, 160, 160, ID_ED_ANS, g_font);
    SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)L"A");
    SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)L"B");
    SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)L"C");
    SendMessageW(cb, CB_ADDSTRING, 0, (LPARAM)L"D");
    SendMessageW(cb, CB_SETCURSEL, 0, 0);
    mk(g_dlgWnd, L"BUTTON", L"确定", WS_TABSTOP | BS_DEFPUSHBUTTON, 330, 380, 120, 38, ID_ED_OK, g_font);
    mk(g_dlgWnd, L"BUTTON", L"取消", WS_TABSTOP, 480, 380, 120, 38, ID_ED_CANCEL, g_font);

    if(q){
        wchar_t tmp[64];
        swprintf(tmp, 64, L"%d", q->id); SetDlgItemTextW(g_dlgWnd, ID_ED_ID, tmp);
        SetDlgItemTextW(g_dlgWnd, ID_ED_CAT, u8(q->category));
        SetDlgItemTextW(g_dlgWnd, ID_ED_STEM, u8(q->stem));
        SetDlgItemTextW(g_dlgWnd, ID_ED_A, u8(q->options[0]));
        SetDlgItemTextW(g_dlgWnd, ID_ED_B, u8(q->options[1]));
        SetDlgItemTextW(g_dlgWnd, ID_ED_C, u8(q->options[2]));
        SetDlgItemTextW(g_dlgWnd, ID_ED_D, u8(q->options[3]));
        SendMessageW(cb, CB_SETCURSEL, q->answer - 'A', 0);
    }else{
        wchar_t tmp[64];
        int maxid = 1000;
        Question *p;
        for(p = g_questions; p; p = p->next) if(p->id > maxid) maxid = p->id;
        swprintf(tmp, 64, L"%d", maxid + 1); SetDlgItemTextW(g_dlgWnd, ID_ED_ID, tmp);
    }
    ShowWindow(g_dlgWnd, SW_SHOW);
    EnableWindow(g_hwnd, FALSE);
    while(!g_dlgDone){
        if(PeekMessage(&msg, NULL, 0, 0, PM_REMOVE)){
            if(msg.message == WM_QUIT){ PostQuitMessage((int)msg.wParam); break; }
            if(msg.hwnd == g_dlgWnd && msg.message == WM_KEYDOWN && msg.wParam == VK_ESCAPE){
                g_dlgDone = 1; break;
            }
            if(!IsDialogMessage(g_dlgWnd, &msg)){ TranslateMessage(&msg); DispatchMessage(&msg); }
        }else WaitMessage();
    }
    EnableWindow(g_hwnd, TRUE);
    DestroyWindow(g_dlgWnd);
    g_dlgWnd = NULL;
}

/* ============ 窗口过程 ============ */
/* 校徽显示控件：WM_PAINT 中用 DrawState 绘制位图 */
static LRESULT CALLBACK LogoProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam){
    if(msg == WM_ERASEBKGND){
        RECT rc; GetClientRect(hwnd, &rc);
        /* 大尺寸(首页)用浅色背景，小尺寸(侧栏)用绿色 */
        FillRect((HDC)wParam, &rc,
                 (rc.right - rc.left) > 150 ? g_hBgBrush : g_hGreenBrush);
        return 1;
    }
    if(msg == WM_PAINT && g_hLogo){
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        RECT rc;
        GetClientRect(hwnd, &rc);
        DrawStateW(dc, NULL, NULL, (LPARAM)g_hLogo, 0,
                   rc.left, rc.top, rc.right - rc.left, rc.bottom - rc.top,
                   DST_BITMAP);
        EndPaint(hwnd, &ps);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}
static LRESULT CALLBACK PanelProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam){
    if(msg == WM_ERASEBKGND){
        HDC dc = (HDC)wParam;
        RECT rc;
        GetClientRect(hwnd, &rc);
        FillRect(dc, &rc, g_hBgBrush);
        return 1;
    }
    if(msg == WM_CTLCOLORSTATIC){
        HDC dc = (HDC)wParam;
        HFONT f = (HFONT)SendMessageW((HWND)lParam, WM_GETFONT, 0, 0);
        COLORREF c = C_INK;
        if(f == g_fontBig || f == g_fontTitle) c = C_GREEN_DEEP;
        else if(f == g_fontSmall) c = C_MUTED;
        SetBkMode(dc, TRANSPARENT);
        SetTextColor(dc, c);
        return (LRESULT)g_hBgBrush;
    }
    /* 面板上的控件是面板的子窗口，命令/通知/自绘消息发给面板而非主窗口，需转发 */
    if(msg == WM_COMMAND || msg == WM_TIMER || msg == WM_NOTIFY || msg == WM_DRAWITEM)
        return WndProc(g_hwnd, msg, wParam, lParam);
    return DefWindowProc(hwnd, msg, wParam, lParam);
}
static LRESULT CALLBACK EditProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam){
    HWND cb;
    wchar_t tmp[512];
    int idx;
    Question *nq;
    if(msg == WM_DRAWITEM){ drawButton((DRAWITEMSTRUCT*)lParam); return TRUE; }
    if(msg == WM_ERASEBKGND){ FillRect((HDC)wParam, &(RECT){0,0,2000,2000}, g_hBgBrush); return 1; }
    if(msg == WM_CTLCOLORSTATIC){
        SetBkMode((HDC)wParam, TRANSPARENT);
        SetTextColor((HDC)wParam, C_INK);
        return (LRESULT)g_hBgBrush;
    }
    if(msg == WM_COMMAND){
        switch(LOWORD(wParam)){
        case ID_ED_OK:
            GetDlgItemTextW(hwnd, ID_ED_ID, tmp, 512);
            idx = _wtoi(tmp);
            if(idx <= 0){ MessageBoxW(hwnd, L"题号必须是正整数", L"提示", MB_ICONWARNING); return 0; }
            GetDlgItemTextW(hwnd, ID_ED_STEM, tmp, 512);
            if(!tmp[0]){ MessageBoxW(hwnd, L"题干不能为空", L"提示", MB_ICONWARNING); return 0; }
            cb = GetDlgItem(hwnd, ID_ED_ANS);
            nq = g_dlgNew ? (Question*)malloc(sizeof(Question)) : g_dlgQ;
            if(!nq){ MessageBoxW(hwnd, L"内存分配失败", L"错误", MB_ICONERROR); return 0; }
            nq->id = idx;
            GetDlgItemTextW(hwnd, ID_ED_STEM, tmp, 512);
            strcpy(nq->stem, toU8(tmp));
            GetDlgItemTextW(hwnd, ID_ED_A, tmp, 512); strcpy(nq->options[0], toU8(tmp));
            GetDlgItemTextW(hwnd, ID_ED_B, tmp, 512); strcpy(nq->options[1], toU8(tmp));
            GetDlgItemTextW(hwnd, ID_ED_C, tmp, 512); strcpy(nq->options[2], toU8(tmp));
            GetDlgItemTextW(hwnd, ID_ED_D, tmp, 512); strcpy(nq->options[3], toU8(tmp));
            {
                char *cat;
                GetDlgItemTextW(hwnd, ID_ED_CAT, tmp, 512);
                cat = toU8(tmp);
                strcpy(nq->category, cat[0] ? cat : "未分类");
            }
            idx = (int)SendMessageW(cb, CB_GETCURSEL, 0, 0);
            if(idx < 0) idx = 0;
            nq->answer = (char)('A' + idx);
            nq->next = NULL;
            if(g_dlgNew){
                if(findById(g_questions, nq->id)){
                    MessageBoxW(hwnd, L"题号已存在", L"提示", MB_ICONWARNING);
                    free(nq); return 0;
                }
                if(!g_questions) g_questions = nq;
                else {
                    Question *tail;
                    for(tail = g_questions; tail->next; tail = tail->next);
                    tail->next = nq;
                }
            }
            g_dlgOK = 1; g_dlgDone = 1;
            return 0;
        case ID_ED_CANCEL:
            g_dlgDone = 1;
            return 0;
        }
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam){
    switch(msg){
    case WM_ERASEBKGND:{
        HDC dc = (HDC)wParam;
        RECT rc;
        GetClientRect(hwnd, &rc);
        FillRect(dc, &rc, g_hBgBrush);
        rc.right = NAV_W;
        FillRect(dc, &rc, g_hGreenBrush);
        return 1;
    }
    case WM_DRAWITEM:
        drawButton((DRAWITEMSTRUCT*)lParam);
        return TRUE;
    case WM_COMMAND:
        switch(LOWORD(wParam)){
        case ID_NAV_HOME:  showPanel(g_panelHome); refreshHome(); break;
        case ID_NAV_ADMIN: showPanel(g_panelLogin); break;
        case ID_NAV_QUIZ:  showPanel(g_panelQuiz); break;
        case ID_NAV_RANK:  showPanel(g_panelRank); refreshRank(); break;
        case ID_NAV_DATA:  showPanel(g_panelData); break;
        case ID_HOME_PLAYER: showPanel(g_panelQuiz); break;
        case ID_HOME_ADMIN:  showPanel(g_panelLogin); break;
        case ID_LOGIN_BTN:{
            char pwd[64];
            GetDlgItemTextA(g_panelLogin, ID_LOGIN_PWD, pwd, sizeof(pwd));
            if(strcmp(pwd, ADMIN_PWD) == 0){
                showPanel(g_panelAdmin); refreshQuestions();
            }else MessageBoxW(hwnd, L"口令错误！", L"登录失败", MB_ICONWARNING);
            break;
        }
        case ID_Q_SEARCH:
            if(HIWORD(wParam) == EN_CHANGE) refreshQuestions();
            break;
        case ID_Q_ADD:
            editQuestionDialog(NULL, 1);
            if(g_dlgOK){ saveQuestions(g_questions); refreshQuestions(); MessageBoxW(hwnd, L"添加成功", L"提示", MB_ICONINFORMATION); }
            break;
        case ID_Q_EDIT:{
            HWND lv = GetDlgItem(g_panelAdmin, ID_Q_LIST);
            int sel = (int)SendMessageW(lv, LVM_GETNEXTITEM, -1, LVNI_SELECTED);
            Question *p = NULL;
            int i;
            if(sel < 0){ MessageBoxW(hwnd, L"请先选中一道题目", L"提示", MB_ICONWARNING); break; }
            for(i = 0, p = g_questions; p && i < sel; p = p->next, i++);
            if(p){ editQuestionDialog(p, 0); if(g_dlgOK){ saveQuestions(g_questions); refreshQuestions(); } }
            break;
        }
        case ID_Q_DEL:{
            HWND lv = GetDlgItem(g_panelAdmin, ID_Q_LIST);
            int sel = (int)SendMessageW(lv, LVM_GETNEXTITEM, -1, LVNI_SELECTED);
            Question *p = NULL, *pre = NULL;
            int i, yes;
            if(sel < 0){ MessageBoxW(hwnd, L"请先选中一道题目", L"提示", MB_ICONWARNING); break; }
            for(i = 0, p = g_questions; p && i < sel; pre = p, p = p->next, i++);
            if(!p) break;
            yes = MessageBoxW(hwnd, L"确认删除选中的题目吗？", L"删除确认", MB_YESNO | MB_ICONQUESTION);
            if(yes == IDYES){
                if(!pre) g_questions = p->next; else pre->next = p->next;
                free(p); saveQuestions(g_questions); refreshQuestions();
            }
            break;
        }
        case ID_Q_REFRESH: refreshQuestions(); break;
        case ID_Z_START:{
            wchar_t wname[MAX_NAME] = L"";
            int n = 0;
            Question *p;
            GetDlgItemTextW(g_panelQuiz, ID_Z_NAME, wname, MAX_NAME);
            if(!wname[0]){ MessageBoxW(hwnd, L"请输入姓名", L"提示", MB_ICONWARNING); break; }
            strcpy(g_playerName, toU8(wname));
            for(p = g_questions; p; p = p->next) n++;
            if(n == 0){ MessageBoxW(hwnd, L"题库为空，无法答题", L"提示", MB_ICONWARNING); break; }
            srand((unsigned)time(NULL));
            randomSelect(g_sel, QUIZ_NUM);
            g_qCount = n < QUIZ_NUM ? n : QUIZ_NUM;
            g_qIndex = 0; g_correct = 0; g_totalUsed = 0; g_inQuiz = 1;
            EnableWindow(GetDlgItem(g_panelQuiz, ID_Z_START), FALSE);
            EnableWindow(GetDlgItem(g_panelQuiz, ID_Z_NAME), FALSE);
            showQuestion();
            SetTimer(g_hwnd, 1, 1000, NULL);
            break;
        }
        case ID_Z_A: answerQuestion('A', 0); break;
        case ID_Z_B: answerQuestion('B', 0); break;
        case ID_Z_C: answerQuestion('C', 0); break;
        case ID_Z_D: answerQuestion('D', 0); break;
        case ID_Z_NEXT: nextQuestion(); break;
        case ID_R_EXPORT:{
            saveScores(g_scores);
            MessageBoxW(hwnd, L"成绩已写入 scores.csv", L"完成", MB_ICONINFORMATION);
            break;
        }
        case ID_D_RELOAD:
            freeAll(); g_questions = loadQuestions(); g_scores = loadScores();
            refreshHome(); refreshQuestions(); refreshRank();
            MessageBoxW(hwnd, L"已从 CSV 重新加载", L"完成", MB_ICONINFORMATION);
            break;
        case ID_D_SAVE:
            saveQuestions(g_questions); saveScores(g_scores);
            MessageBoxW(hwnd, L"数据已保存到 CSV", L"完成", MB_ICONINFORMATION);
            break;
        case ID_D_CLEAR:
            if(MessageBoxW(hwnd, L"确定清空全部成绩吗？", L"确认", MB_YESNO | MB_ICONWARNING) == IDYES){
                Score *s;
                while(g_scores){ s = g_scores->next; free(g_scores); g_scores = s; }
                saveScores(g_scores); refreshRank(); refreshHome();
            }
            break;
        }
        return 0;
    case WM_TIMER:{
        wchar_t buf[64];
        if(wParam != 1 || !g_inQuiz || g_answered) return 0;
        g_left--;
        SendMessageW(GetDlgItem(g_panelQuiz, ID_Z_BAR), PBM_SETPOS, g_left * 100 / TIME_LIMIT, 0);
        swprintf(buf, 64, L"剩余 %d 秒", g_left > 0 ? g_left : 0);
        SetDlgItemTextW(g_panelQuiz, ID_Z_TIME, buf);
        if(g_left <= 0) answerQuestion(0, 1);
        return 0;
    }
    case WM_CLOSE:
        saveQuestions(g_questions);
        saveScores(g_scores);
        freeAll();
        DestroyWindow(hwnd);
        return 0;
    case WM_DESTROY:
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

/* ============ 界面构建 ============ */
static void buildUI(void){
    WNDCLASSW wc;
    ZeroMemory(&wc, sizeof(wc));
    wc.lpfnWndProc = WndProc;
    wc.hInstance = g_hInst;
    wc.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH);
    wc.lpszClassName = L"QuizMain";
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    RegisterClassW(&wc);

    wc.lpfnWndProc = PanelProc;
    wc.lpszClassName = L"QuizPanel";
    RegisterClassW(&wc);

    wc.lpfnWndProc = DlgProc;
    wc.lpszClassName = L"QuizDlg";
    wc.hbrBackground = (HBRUSH)GetStockObject(WHITE_BRUSH);
    RegisterClassW(&wc);

    wc.lpfnWndProc = EditProc;
    wc.lpszClassName = L"QuizEditDlg";
    RegisterClassW(&wc);

    wc.lpfnWndProc = LogoProc;
    wc.lpszClassName = L"QuizLogo";
    wc.hbrBackground = NULL;
    RegisterClassW(&wc);

    g_hInst = GetModuleHandle(NULL);
    g_hLogo = (HBITMAP)LoadImageW(NULL, L"logo.bmp", IMAGE_BITMAP, 0, 0, LR_LOADFROMFILE);
    g_hGreenBrush = CreateSolidBrush(C_GREEN);
    g_hBgBrush    = CreateSolidBrush(C_GREEN_PALE);
    g_hPaleBrush  = CreateSolidBrush(C_GREEN_LIGHT);
    g_font = CreateFontW(18, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
                         0, 0, 0, 0, L"微软雅黑");
    g_fontBig = CreateFontW(34, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET,
                            0, 0, 0, 0, L"微软雅黑");
    g_fontSmall = CreateFontW(15, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
                              0, 0, 0, 0, L"微软雅黑");
    g_fontTitle = CreateFontW(22, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET,
                              0, 0, 0, 0, L"微软雅黑");

    g_hwnd = CreateWindowExW(0, L"QuizMain", L"环保知识竞赛问答系统",
        WS_OVERLAPPEDWINDOW & ~WS_THICKFRAME & ~WS_MAXIMIZEBOX,
        CW_USEDEFAULT, CW_USEDEFAULT, WIN_W, WIN_H, NULL, NULL, g_hInst, NULL);

    /* 左侧导航：顶部校徽 + 校名 */
    mk(g_hwnd, L"QuizLogo", L"", 0, (NAV_W - 120) / 2, 18, 120, 120, 0, NULL);
    mk(g_hwnd, L"STATIC", L"河北环境工程学院", 0, 10, 142, NAV_W - 20, 28, 0, g_fontSmall);
    mk(g_hwnd, L"STATIC", L"环保知识竞赛系统", 0, 10, 168, NAV_W - 20, 26, 0, g_fontSmall);
    /* 导航按钮 */
    mk(g_hwnd, L"BUTTON", L"🏠  首页", 0, 20, 215, NAV_W - 40, 48, ID_NAV_HOME, g_font);
    mk(g_hwnd, L"BUTTON", L"🔐  管理员", 0, 20, 275, NAV_W - 40, 48, ID_NAV_ADMIN, g_font);
    mk(g_hwnd, L"BUTTON", L"🎯  开始答题", 0, 20, 335, NAV_W - 40, 48, ID_NAV_QUIZ, g_font);
    mk(g_hwnd, L"BUTTON", L"🏆  成绩排名", 0, 20, 395, NAV_W - 40, 48, ID_NAV_RANK, g_font);
    mk(g_hwnd, L"BUTTON", L"💾  数据管理", 0, 20, 455, NAV_W - 40, 48, ID_NAV_DATA, g_font);
    mk(g_hwnd, L"STATIC", L"纯 C / Win32", 0, 20, 620, NAV_W - 40, 30, 0, g_fontSmall);

    /* 面板容器 */
    g_panelHome  = mk(g_hwnd, L"QuizPanel", L"", 0, NAV_W, 0, WIN_W - NAV_W, WIN_H - 40, 0, NULL);
    g_panelLogin = mk(g_hwnd, L"QuizPanel", L"", 0, NAV_W, 0, WIN_W - NAV_W, WIN_H - 40, 0, NULL);
    g_panelAdmin = mk(g_hwnd, L"QuizPanel", L"", 0, NAV_W, 0, WIN_W - NAV_W, WIN_H - 40, 0, NULL);
    g_panelQuiz  = mk(g_hwnd, L"QuizPanel", L"", 0, NAV_W, 0, WIN_W - NAV_W, WIN_H - 40, 0, NULL);
    g_panelRank  = mk(g_hwnd, L"QuizPanel", L"", 0, NAV_W, 0, WIN_W - NAV_W, WIN_H - 40, 0, NULL);
    g_panelData  = mk(g_hwnd, L"QuizPanel", L"", 0, NAV_W, 0, WIN_W - NAV_W, WIN_H - 40, 0, NULL);

    /* 首页：左侧标题 + 右侧大校徽 */
    mk(g_panelHome, L"STATIC", L"🌿  环保知识竞赛问答系统", 0, 50, 70, 560, 60, 0, g_fontBig);
    mk(g_panelHome, L"STATIC", L"学习环保知识，参与限时挑战 · 绿色行动，从知识开始",
       0, 52, 140, 560, 34, 0, g_font);
    mk(g_panelHome, L"STATIC", L"", 0, 52, 205, 560, 40, 1701, g_fontTitle);
    mk(g_panelHome, L"BUTTON", L"▶  选手入口  ·  开始限时挑战", 0, 50, 300, 330, 82, ID_HOME_PLAYER, g_font);
    mk(g_panelHome, L"BUTTON", L"⚙  管理员入口  ·  题库与成绩", 0, 410, 300, 330, 82, ID_HOME_ADMIN, g_font);
    mk(g_panelHome, L"STATIC", L"每次随机抽取 10 道题，每题限时 3 分钟，超时自动判错。",
       0, 52, 430, 560, 34, 0, g_fontSmall);
    mk(g_panelHome, L"QuizLogo", L"", 0, 630, 60, 200, 200, 0, NULL);

    /* 登录 */
    mk(g_panelLogin, L"STATIC", L"管理员登录", 0, 60, 100, 400, 50, 0, g_fontBig);
    mk(g_panelLogin, L"STATIC", L"请输入管理员口令", 0, 60, 190, 200, 30, 0, g_font);
    mk(g_panelLogin, L"EDIT", L"", WS_BORDER | WS_TABSTOP | ES_PASSWORD,
       60, 230, 360, 36, ID_LOGIN_PWD, g_font);
    mk(g_panelLogin, L"BUTTON", L"确认登录", WS_TABSTOP | BS_DEFPUSHBUTTON,
       60, 300, 180, 44, ID_LOGIN_BTN, g_font);
    mk(g_panelLogin, L"STATIC", L"口令与控制台版一致：GLY", 0, 60, 380, 400, 30, 0, g_fontSmall);

    /* 题库管理 */
    mk(g_panelAdmin, L"EDIT", L"", WS_BORDER | WS_TABSTOP, 20, 14, 240, 30, ID_Q_SEARCH, g_font);
    mk(g_panelAdmin, L"BUTTON", L"添加", 0, 270, 14, 90, 30, ID_Q_ADD, g_fontSmall);
    mk(g_panelAdmin, L"BUTTON", L"修改", 0, 366, 14, 90, 30, ID_Q_EDIT, g_fontSmall);
    mk(g_panelAdmin, L"BUTTON", L"删除", 0, 462, 14, 90, 30, ID_Q_DEL, g_fontSmall);
    mk(g_panelAdmin, L"BUTTON", L"刷新", 0, 558, 14, 90, 30, ID_Q_REFRESH, g_fontSmall);
    {
        HWND lv = mk(g_panelAdmin, WC_LISTVIEWW, L"",
            LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | WS_BORDER,
            20, 56, 780, 520, ID_Q_LIST, g_fontSmall);
        SendMessageW(lv, LVM_SETEXTENDEDLISTVIEWSTYLE, 0, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
        lvColumn(lv, 0, L"题号", 65);
        lvColumn(lv, 1, L"题干", 265);
        lvColumn(lv, 2, L"A", 90);
        lvColumn(lv, 3, L"B", 90);
        lvColumn(lv, 4, L"C", 80);
        lvColumn(lv, 5, L"D", 80);
        lvColumn(lv, 6, L"答案", 50);
        lvColumn(lv, 7, L"类别", 90);
        refreshQuestions();
    }
    mk(g_panelAdmin, L"STATIC", L"", 0, 20, 586, 400, 28, ID_Q_STATUS, g_fontSmall);

    /* 答题 */
    mk(g_panelQuiz, L"STATIC", L"选手", 0, 20, 14, 50, 28, 0, g_fontSmall);
    mk(g_panelQuiz, L"EDIT", L"", WS_BORDER | WS_TABSTOP, 70, 12, 170, 30, ID_Z_NAME, g_fontSmall);
    mk(g_panelQuiz, L"BUTTON", L"开始答题", WS_TABSTOP, 250, 12, 120, 30, ID_Z_START, g_fontSmall);
    mk(g_panelQuiz, L"STATIC", L"", 0, 20, 56, 760, 28, ID_Z_PROGRESS, g_fontSmall);
    {
        HWND bar = mk(g_panelQuiz, PROGRESS_CLASSW, L"", 0, 20, 90, 760, 18, ID_Z_BAR, NULL);
        SendMessageW(bar, PBM_SETRANGE, 0, MAKELPARAM(0, 100));
        SendMessageW(bar, PBM_SETPOS, 100, 0);
    }
    mk(g_panelQuiz, L"STATIC", L"剩余 180 秒", 0, 20, 118, 300, 28, ID_Z_TIME, g_fontSmall);
    mk(g_panelQuiz, L"STATIC", L"", 0, 20, 158, 760, 96, ID_Z_STEM, g_font);
    mk(g_panelQuiz, L"BUTTON", L"", 0, 20, 270, 370, 50, ID_Z_A, g_font);
    mk(g_panelQuiz, L"BUTTON", L"", 0, 410, 270, 370, 50, ID_Z_B, g_font);
    mk(g_panelQuiz, L"BUTTON", L"", 0, 20, 332, 370, 50, ID_Z_C, g_font);
    mk(g_panelQuiz, L"BUTTON", L"", 0, 410, 332, 370, 50, ID_Z_D, g_font);
    mk(g_panelQuiz, L"STATIC", L"", 0, 20, 404, 760, 36, ID_Z_FEEDBACK, g_fontSmall);
    mk(g_panelQuiz, L"BUTTON", L"下一题 →", 0, 20, 458, 160, 40, ID_Z_NEXT, g_font);
    EnableWindow(GetDlgItem(g_panelQuiz, ID_Z_NEXT), FALSE);

    /* 排名 */
    {
        HWND lv = mk(g_panelRank, WC_LISTVIEWW, L"",
            LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS | WS_BORDER,
            20, 20, 780, 540, ID_R_LIST, g_fontSmall);
        SendMessageW(lv, LVM_SETEXTENDEDLISTVIEWSTYLE, 0, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES);
        lvColumn(lv, 0, L"名次", 70);
        lvColumn(lv, 1, L"姓名", 160);
        lvColumn(lv, 2, L"得分", 90);
        lvColumn(lv, 3, L"答对", 100);
        lvColumn(lv, 4, L"用时(秒)", 120);
        lvColumn(lv, 5, L"日期", 150);
        refreshRank();
    }
    mk(g_panelRank, L"BUTTON", L"写入 scores.csv", 0, 20, 580, 180, 36, ID_R_EXPORT, g_fontSmall);

    /* 数据 */
    mk(g_panelData, L"STATIC", L"数据管理", 0, 40, 50, 500, 50, 0, g_fontBig);
    mk(g_panelData, L"BUTTON", L"从 CSV 重新加载", 0, 40, 150, 240, 46, ID_D_RELOAD, g_font);
    mk(g_panelData, L"BUTTON", L"保存全部到 CSV", 0, 40, 216, 240, 46, ID_D_SAVE, g_font);
    mk(g_panelData, L"BUTTON", L"清空成绩", 0, 40, 282, 240, 46, ID_D_CLEAR, g_font);
    mk(g_panelData, L"STATIC", L"题库与成绩保存在 questions.csv / scores.csv，与控制台版 quiz.c 完全兼容。",
       0, 40, 380, 740, 34, 0, g_fontSmall);
    mk(g_panelData, L"STATIC", L"程序退出时会自动保存全部数据。",
       0, 40, 420, 740, 34, 0, g_fontSmall);

    showPanel(g_panelHome);
    refreshHome();
    ShowWindow(g_hwnd, SW_SHOW);
    UpdateWindow(g_hwnd);
}

static LRESULT CALLBACK DlgProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam){
    if(msg == WM_DRAWITEM){ drawButton((DRAWITEMSTRUCT*)lParam); return TRUE; }
    if(msg == WM_ERASEBKGND){ FillRect((HDC)wParam, &(RECT){0,0,2000,2000}, g_hBgBrush); return 1; }
    if(msg == WM_CLOSE) DestroyWindow(hwnd);
    return DefWindowProc(hwnd, msg, wParam, lParam);
}

int WINAPI WinMain(HINSTANCE hInstance, HINSTANCE hPrev, LPSTR lpCmdLine, int nShow){
    INITCOMMONCONTROLSEX ice;
    MSG msg;
    (void)hPrev; (void)lpCmdLine; (void)nShow;
    g_hInst = hInstance;
    ice.dwSize = sizeof(ice);
    ice.dwICC = ICC_LISTVIEW_CLASSES | ICC_PROGRESS_CLASS;
    InitCommonControlsEx(&ice);
    g_questions = loadQuestions();
    g_scores = loadScores();
    buildUI();
    while(GetMessage(&msg, NULL, 0, 0) > 0){
        TranslateMessage(&msg);
        DispatchMessage(&msg);
    }
    return (int)msg.wParam;
}
