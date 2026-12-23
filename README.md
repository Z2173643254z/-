[Uploading quiz_gui.c…]()
/*
 * 环保知识竞赛问答系统 v2.0 —— 图形界面版
 * 纯 C 语言（Win32 API + Windows 内置 WIC 图像解码，无第三方库）
 * 单文件 / CSV 存储 / 支持题目分类配图、题目文字逐一展现、答题进度条
 * 编码：UTF-8
 */
#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <wincodec.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <ctype.h>

/* ==================== 常量与数据结构 ==================== */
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

#define WIN_W         1120
#define WIN_H         760
#define HEAD_H        66
#define UI_W          56
#define REVEAL_TOTAL   900     /* 题目文字逐一展现总时长(ms) */
#define BTN_MAX       32
#define EDIT_MAX      10
#define EDIT_ID_BASE  200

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

typedef struct { int id, x, y, w, h, style; char label[64]; } Button;
typedef struct { int id, x, y, w, h, maxLen; BOOL password; } EditBox;
typedef struct { HBITMAP bmp; int w, h; } Img;

/* 图片索引 */
enum {
    IMG_GARBAGE = 0,   /* 垃圾分类 */
    IMG_HOLIDAY,       /* 环保节日 */
    IMG_SUSTAIN,       /* 可持续发展 */
    IMG_ECOLOGY,       /* 生态保护 */
    IMG_GREENLIFE,     /* 绿色生活 */
    IMG_ENERGY,        /* 能源 */
    IMG_CLIMATE,       /* 气候变化 */
    IMG_POLLUTION,     /* 环境污染 */
    IMG_WATER,         /* 水资源 */
    IMG_ADMIN_BG,      /* 管理员页面图片 */
    IMG_COUNT
};

static const wchar_t *g_imgFiles[IMG_COUNT] = {
    L"images\\垃圾分类.jpg",
    L"images\\环保节日.jpg",
    L"images\\可持续发展.webp",
    L"images\\生态保护.webp",
    L"images\\绿色生活.webp",
    L"images\\能源.webp",
    L"images\\气候变化.webp",
    L"images\\环境污染.jpg",
    L"images\\水资源.webp",
    L"images\\管理员页面图片.jpg"
};

typedef enum {
    SCR_MAIN, SCR_ADMIN_LOGIN, SCR_ADMIN_MENU, SCR_ADMIN_QMENU,
    SCR_ADMIN_QLIST, SCR_ADMIN_QEDIT, SCR_ADMIN_QDEL,
    SCR_RANKING, SCR_PLAYER_NAME, SCR_PLAYER_MENU,
    SCR_QUIZ, SCR_SAVE_SCORE, SCR_NOTICE
} Screen;

/* ==================== 全局状态 ==================== */
static Question *g_questions = NULL;
static Score    *g_scores    = NULL;
static Img       g_img[IMG_COUNT];
static HWND      g_hwnd = NULL;
static HWND      g_hEdit[EDIT_MAX];
static EditBox   g_edits[EDIT_MAX];
static int       g_editCount = 0;
static Button    g_btns[BTN_MAX];
static int       g_btnCount = 0;
static int       g_hoverBtn = -1;

static Screen    g_screen = SCR_MAIN;
static Screen    g_backScreen = SCR_MAIN;
static char      g_notice[256];
static char      g_playerName[MAX_NAME];

static int       g_editMode = 0;      /* 0=添加题目 1=修改题目 */
static int       g_listPage = 0;
static int       g_delId = 0;

/* 答题状态 */
static int       g_sel[QUIZ_NUM];
static Question *g_qs[QUIZ_NUM];
static int       g_quizCount = 0;
static int       g_quizIdx = 0;
static int       g_correct = 0;
static int       g_answered = 0;      /* 已完成题数，驱动进度条 */
static int       g_used[QUIZ_NUM];
static char      g_ans[QUIZ_NUM];
static time_t    g_quizStart;
static time_t    g_qStart;
static int       g_awaitNext = 0;
static DWORD     g_revealStart = 0;
static int       g_revealActive = 0;
static double    g_progressShown = 0.0;
static int       g_lastScore = 0;
static int       g_lastDuration = 0;

/* 离屏缓冲（题目文字逐一展现用） */
static HDC       g_cardDC = NULL;
static HBITMAP   g_cardBmp = NULL;
static int       g_cardW = 0, g_cardH = 0;
static HDC       g_alphaDC = NULL;
static HBITMAP   g_alphaBmp = NULL;

/* 题目卡片缓存：按已展现字数缓存，字数不变时无需重绘 */
typedef struct {
    Question *q;
    int w, h, cur, total, showResult, used, fontSizeBoost, revealChars;
    char picked;
} CardKey;
static CardKey  g_cardKey;
static int      g_cardKeyValid = 0;

/* 整屏双缓冲缓存：避免每帧创建/销毁 DC 和位图 */
static HDC      g_screenDC = NULL;
static HBITMAP  g_screenBmp = NULL;
static HGDIOBJ  g_screenOldBmp = NULL;

/* 字体缓存：drawText 每帧调用几十次，避免反复 CreateFontW */
#define FONT_CACHE_MAX 32
typedef struct { int size, weight; HFONT font; } FontEntry;
static FontEntry g_fontCache[FONT_CACHE_MAX];
static int       g_fontCacheCount = 0;

/* ==================== UTF-8 -> UTF-16 工具 ==================== */
static wchar_t g_wbuf[2048];
static const wchar_t *W(const char *s) {
    MultiByteToWideChar(CP_UTF8, 0, s ? s : "", -1, g_wbuf, 2048);
    return g_wbuf;
}
static void toW(const char *s, wchar_t *out, int cap) {
    MultiByteToWideChar(CP_UTF8, 0, s ? s : "", -1, out, cap);
}
static void getEditUtf8(int idx, char *out, int cap) {
    wchar_t w[256] = { 0 };
    if (idx < 0 || idx >= g_editCount || !g_hEdit[idx] || !IsWindow(g_hEdit[idx])) {
        if (cap > 0) out[0] = '\0';
        return;
    }
    GetWindowTextW(g_hEdit[idx], w, 256);
    WideCharToMultiByte(CP_UTF8, 0, w, -1, out, cap, NULL, NULL);
}

/* 按 UTF-8 字符（而非字节）计数/截取，避免中文逐字展现时出现乱码 */
static int utf8Step(const unsigned char *p) {
    unsigned char c = p ? *p : 0;
    if (c < 0x80) return 1;
    if ((c & 0xE0) == 0xC0) return 2;
    if ((c & 0xF0) == 0xE0) return 3;
    if ((c & 0xF8) == 0xF0) return 4;
    return 1;
}
static int utf8CharCount(const char *s) {
    int n = 0;
    const unsigned char *p = (const unsigned char *)(s ? s : "");
    while (*p) { p += utf8Step(p); n++; }
    return n;
}
static int utf8CopyChars(char *dst, const char *src, int count, int cap) {
    int used = 0, chars = 0;
    const unsigned char *p = (const unsigned char *)(src ? src : "");
    if (cap <= 0) return 0;
    while (*p && chars < count) {
        int step = utf8Step(p);
        if (used + step >= cap) break;
        memcpy(dst + used, p, step);
        used += step; p += step; chars++;
    }
    dst[used] = '\0';
    return chars;
}

/* ==================== WIC 图像加载（支持 JPG / PNG / WebP） ==================== */
static HBITMAP loadImageWIC(const wchar_t *path, int *ow, int *oh) {
    IWICImagingFactory *factory = NULL;
    IWICBitmapDecoder *decoder = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICFormatConverter *conv = NULL;
    BITMAPINFO bmi;
    void *bits = NULL;
    HBITMAP hbmp = NULL;
    UINT w = 0, h = 0;
    HRESULT hr;
    LONG stride;

    hr = CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
                          &IID_IWICImagingFactory, (void**)&factory);
    if (FAILED(hr)) return NULL;
    hr = factory->lpVtbl->CreateDecoderFromFilename(factory, path, NULL,
            GENERIC_READ, WICDecodeMetadataCacheOnLoad, &decoder);
    if (FAILED(hr)) goto done;
    hr = decoder->lpVtbl->GetFrame(decoder, 0, &frame);
    if (FAILED(hr)) goto done;
    frame->lpVtbl->GetSize(frame, &w, &h);
    hr = factory->lpVtbl->CreateFormatConverter(factory, &conv);
    if (FAILED(hr)) goto done;
    hr = conv->lpVtbl->Initialize(conv, (IWICBitmapSource*)frame,
            &GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone,
            NULL, 0.0, WICBitmapPaletteTypeCustom);
    if (FAILED(hr)) goto done;

    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = (LONG)w;
    bmi.bmiHeader.biHeight = -(LONG)h;   /* 自上而下 */
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    bmi.bmiHeader.biCompression = BI_RGB;
    stride = (LONG)(w * 4);
    hbmp = CreateDIBSection(NULL, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
    if (hbmp && bits) {
        conv->lpVtbl->CopyPixels(conv, NULL, stride, stride * h, (BYTE*)bits);
        *ow = (int)w; *oh = (int)h;
    }
done:
    if (conv) conv->lpVtbl->Release(conv);
    if (frame) frame->lpVtbl->Release(frame);
    if (decoder) decoder->lpVtbl->Release(decoder);
    if (factory) factory->lpVtbl->Release(factory);
    return hbmp;
}

static void loadAllImages(void) {
    wchar_t dir[MAX_PATH], path[MAX_PATH];
    GetModuleFileNameW(NULL, dir, MAX_PATH);
    wchar_t *p = wcsrchr(dir, L'\\');
    if (p) *(p + 1) = L'\0'; else dir[0] = L'\0';
    for (int i = 0; i < IMG_COUNT; i++) {
        swprintf(path, MAX_PATH, L"%s%s", dir, g_imgFiles[i]);
        g_img[i].bmp = loadImageWIC(path, &g_img[i].w, &g_img[i].h);
    }
}

static void freeAllImages(void) {
    for (int i = 0; i < IMG_COUNT; i++)
        if (g_img[i].bmp) DeleteObject(g_img[i].bmp);
}

/* 按题目类别选择配图 */
static int categoryImage(const char *cat) {
    if (!cat) return IMG_ECOLOGY;
    if (strcmp(cat, "垃圾分类") == 0)   return IMG_GARBAGE;
    if (strcmp(cat, "环保节日") == 0)   return IMG_HOLIDAY;
    if (strcmp(cat, "可持续发展") == 0) return IMG_SUSTAIN;
    if (strcmp(cat, "生态保护") == 0)   return IMG_ECOLOGY;
    if (strcmp(cat, "绿色生活") == 0)   return IMG_GREENLIFE;
    if (strcmp(cat, "能源") == 0)       return IMG_ENERGY;
    if (strcmp(cat, "气候变化") == 0)   return IMG_CLIMATE;
    if (strcmp(cat, "环境污染") == 0 ||
        strcmp(cat, "空气污染") == 0)   return IMG_POLLUTION;
    if (strcmp(cat, "水资源") == 0)     return IMG_WATER;
    return IMG_ECOLOGY;
}

/* ==================== 数据层（CSV 与链表） ==================== */
static int parseCSVLine(char *line, char fields[][MAX_STEM], int maxFields) {
    int inQuote = 0, idx = 0, k = 0, i;
    for (i = 0; line[i] != '\0'; i++)
        if (line[i] == '\n' || line[i] == '\r') { line[i] = '\0'; break; }
    for (i = 0; line[i] != '\0' && idx < maxFields; i++) {
        char c = line[i];
        if (c == '"') inQuote = !inQuote;
        else if (c == ',' && !inQuote) { fields[idx][k] = '\0'; idx++; k = 0; }
        else if (k < MAX_STEM - 1) fields[idx][k++] = c;
    }
    if (idx < maxFields) { fields[idx][k] = '\0'; idx++; }
    return idx;
}

static Question* loadQuestions(void) {
    FILE *fp = fopen(Q_FILE, "r");
    Question *head = NULL, *tail = NULL, *q;
    char line[1024], fields[8][MAX_STEM];
    int n, i;
    if (!fp) return NULL;
    if (fgets(line, sizeof(line), fp) == NULL) { fclose(fp); return NULL; }
    while (fgets(line, sizeof(line), fp) != NULL) {
        n = parseCSVLine(line, fields, 8);
        if (n < 8) continue;
        q = (Question*)calloc(1, sizeof(Question));
        if (!q) continue;
        q->id = atoi(fields[0]);
        strncpy(q->stem, fields[1], MAX_STEM - 1);
        for (i = 0; i < 4; i++) strncpy(q->options[i], fields[2 + i], MAX_OPT - 1);
        q->answer = fields[6][0] ? fields[6][0] : 'A';
        strncpy(q->category, fields[7], MAX_CATEGORY - 1);
        if (!head) head = tail = q;
        else { tail->next = q; tail = q; }
    }
    fclose(fp);
    return head;
}

static int saveQuestions(Question *head) {
    FILE *fp = fopen(Q_FILE, "w");
    Question *p;
    if (!fp) return 0;
    fprintf(fp, "题号,题干,选项A,选项B,选项C,选项D,答案,类别\n");
    for (p = head; p; p = p->next)
        fprintf(fp, "%d,\"%s\",\"%s\",\"%s\",\"%s\",\"%s\",%c,%s\n",
                p->id, p->stem, p->options[0], p->options[1],
                p->options[2], p->options[3], p->answer, p->category);
    fclose(fp);
    return 1;
}

static Score* loadScores(void) {
    FILE *fp = fopen(S_FILE, "r");
    Score *head = NULL, *tail = NULL, *s;
    char line[1024], fields[6][MAX_STEM];
    int n;
    if (!fp) return NULL;
    if (fgets(line, sizeof(line), fp) == NULL) { fclose(fp); return NULL; }
    while (fgets(line, sizeof(line), fp) != NULL) {
        n = parseCSVLine(line, fields, 6);
        if (n < 6) continue;
        s = (Score*)calloc(1, sizeof(Score));
        if (!s) continue;
        strncpy(s->name, fields[0], MAX_NAME - 1);
        s->score = atoi(fields[1]);
        s->correct = atoi(fields[2]);
        s->total = atoi(fields[3]);
        s->duration = atoi(fields[4]);
        strncpy(s->date, fields[5], MAX_DATE - 1);
        if (!head) head = tail = s;
        else { tail->next = s; tail = s; }
    }
    fclose(fp);
    return head;
}

static int saveScores(Score *head) {
    FILE *fp = fopen(S_FILE, "w");
    Score *p;
    if (!fp) return 0;
    fprintf(fp, "姓名,得分,答对数,总题数,用时(秒),答题日期\n");
    for (p = head; p; p = p->next)
        fprintf(fp, "%s,%d,%d,%d,%d,%s\n",
                p->name, p->score, p->correct, p->total, p->duration, p->date);
    fclose(fp);
    return 1;
}

static Question* findById(Question *head, int id) {
    for (Question *p = head; p; p = p->next) if (p->id == id) return p;
    return NULL;
}
static Question* getByIndex(Question *head, int index) {
    int i = 0;
    Question *p;
    for (p = head; p && i < index; p = p->next, i++);
    return p;
}
static int randomSelect(Question *head, int sel[], int n) {
    int count = 0, i, j, tmp, m;
    int *idx;
    for (Question *p = head; p; p = p->next) count++;
    if (count == 0) return 0;
    idx = (int*)malloc(sizeof(int) * count);
    if (!idx) return 0;
    for (i = 0; i < count; i++) idx[i] = i;
    for (i = count - 1; i > 0; i--) {
        j = rand() % (i + 1);
        tmp = idx[i]; idx[i] = idx[j]; idx[j] = tmp;
    }
    m = count < n ? count : n;
    for (i = 0; i < m; i++) sel[i] = idx[i];
    free(idx);
    return m;
}
static void recordScore(Score **head, Score *rec) {
    Score *p;
    rec->next = NULL;
    if (!*head) { *head = rec; return; }
    for (p = *head; p->next; p = p->next);
    p->next = rec;
}
static void sortScores(Score *head) {
    char tname[MAX_NAME], tdate[MAX_DATE];
    int ti;
    for (Score *p = head; p && p->next; p = p->next)
        for (Score *q = p->next; q; q = q->next)
            if (p->score < q->score) {
                /* 只交换数据域，绝不交换 next 指针 */
                strcpy(tname, p->name); strcpy(p->name, q->name); strcpy(q->name, tname);
                ti = p->score;    p->score    = q->score;    q->score    = ti;
                ti = p->correct;  p->correct  = q->correct;  q->correct  = ti;
                ti = p->total;    p->total    = q->total;    q->total    = ti;
                ti = p->duration; p->duration = q->duration; q->duration = ti;
                strcpy(tdate, p->date); strcpy(p->date, q->date); strcpy(q->date, tdate);
            }
}
static void freeQuestionList(Question *head) {
    while (head) { Question *t = head->next; free(head); head = t; }
}
static void freeScoreList(Score *head) {
    while (head) { Score *t = head->next; free(head); head = t; }
}

/* ==================== 绘图工具 ==================== */
static void fillAlpha(HDC dc, int x, int y, int w, int h, BYTE r, BYTE g, BYTE b, BYTE a) {
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, 0 };
    BITMAPINFO bmi;
    RGBQUAD q = { b, g, r, a };
    void *bits = NULL;
    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = 1;
    bmi.bmiHeader.biHeight = -1;
    bmi.bmiHeader.biPlanes = 1;
    bmi.bmiHeader.biBitCount = 32;
    if (!g_alphaBmp) {
        g_alphaBmp = CreateDIBSection(NULL, &bmi, DIB_RGB_COLORS, &bits, NULL, 0);
        g_alphaDC = CreateCompatibleDC(NULL);
        SelectObject(g_alphaDC, g_alphaBmp);
    }
    SetDIBits(g_alphaDC, g_alphaBmp, 0, 1, &q, &bmi, DIB_RGB_COLORS);
    AlphaBlend(dc, x, y, w, h, g_alphaDC, 0, 0, 1, 1, bf);
}

static void drawImg(HDC dc, int idx, int x, int y, int w, int h) {
    if (idx < 0 || idx >= IMG_COUNT || !g_img[idx].bmp) return;
    HDC mem = CreateCompatibleDC(dc);
    HBITMAP old = (HBITMAP)SelectObject(mem, g_img[idx].bmp);
    BLENDFUNCTION bf = { AC_SRC_OVER, 0, 255, 0 };
    AlphaBlend(dc, x, y, w, h, mem, 0, 0, g_img[idx].w, g_img[idx].h, bf);
    SelectObject(mem, old);
    DeleteDC(mem);
}

static void drawImgFramed(HDC dc, int idx, int x, int y, int w, int h) {
    drawImg(dc, idx, x, y, w, h);
    HPEN pen = CreatePen(PS_SOLID, 2, RGB(120, 180, 130));
    HGDIOBJ old = SelectObject(dc, pen);
    SelectObject(dc, GetStockObject(NULL_BRUSH));
    RoundRect(dc, x, y, x + w, y + h, 12, 12);
    SelectObject(dc, old);
    DeleteObject(pen);
}

static void roundedBox(HDC dc, int x, int y, int w, int h, int rad,
                       COLORREF fill, COLORREF border, int borderW) {
    HBRUSH br = CreateSolidBrush(fill);
    HPEN pen = CreatePen(PS_SOLID, borderW, border);
    HGDIOBJ ob = SelectObject(dc, br), op = SelectObject(dc, pen);
    RoundRect(dc, x, y, x + w, y + h, rad, rad);
    SelectObject(dc, ob); SelectObject(dc, op);
    DeleteObject(br); DeleteObject(pen);
}

static HFONT getCachedFont(int size, int weight, int *owned) {
    for (int i = 0; i < g_fontCacheCount; i++) {
        if (g_fontCache[i].size == size && g_fontCache[i].weight == weight) {
            *owned = 0;
            return g_fontCache[i].font;
        }
    }
    HFONT font = CreateFontW(-size, 0, 0, 0, weight, 0, 0, 0,
        DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS,
        CLEARTYPE_QUALITY, DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei");
    *owned = 1;
    if (font && g_fontCacheCount < FONT_CACHE_MAX) {
        FontEntry *e = &g_fontCache[g_fontCacheCount++];
        e->size = size; e->weight = weight; e->font = font;
        *owned = 0;
    }
    return font;
}

static void drawText(HDC dc, const char *utf8, int x, int y, int w, int h,
                     int size, int weight, COLORREF color, UINT flags) {
    int owned = 0;
    HFONT font = getCachedFont(size, weight, &owned);
    if (!font) return;
    HGDIOBJ old = SelectObject(dc, font);
    SetBkMode(dc, TRANSPARENT);
    SetTextColor(dc, color);
    RECT rc = { x, y, x + w, y + h };
    DrawTextW(dc, W(utf8), -1, &rc, flags);
    SelectObject(dc, old);
    if (owned) DeleteObject(font);
}

/* 逐字展现：按剩余字数截取文本，保持 UTF-8 字符完整 */
static void drawRevealedText(HDC dc, const char *text, int x, int y, int w, int h,
                             int size, int weight, COLORREF color, UINT flags,
                             int *left) {
    char buf[1024];
    if (*left < 0) { drawText(dc, text, x, y, w, h, size, weight, color, flags); return; }
    int n = utf8CopyChars(buf, text, *left, (int)sizeof(buf));
    *left -= n;
    if (n > 0) drawText(dc, buf, x, y, w, h, size, weight, color, flags);
}

/* 题干 + 选项的总字符数，用于把动画进度映射为已出现字数 */
static int questionRevealChars(const Question *q) {
    if (!q) return 0;
    int n = utf8CharCount(q->stem);
    for (int i = 0; i < 4; i++) {
        char line[160];
        if (strcmp(q->options[i], "—") == 0) continue;
        sprintf(line, "%c. %s", 'A' + i, q->options[i]);
        n += utf8CharCount(line);
    }
    return n;
}

/* 按钮：style 0=主绿 1=白底绿边 2=红 3=浅绿 */
static void drawButton(HDC dc, const Button *b, BOOL hover) {
    COLORREF fill, border, txt;
    int fs = 18;
    switch (b->style) {
        case 0: fill = hover ? RGB(34,139,86) : RGB(46,150,96); border = RGB(30,120,74); txt = RGB(255,255,255); break;
        case 2: fill = hover ? RGB(215,72,72) : RGB(232,92,92); border = RGB(190,60,60); txt = RGB(255,255,255); break;
        case 3: fill = hover ? RGB(215,240,222) : RGB(232,246,236); border = RGB(150,205,168); txt = RGB(28,90,55); break;
        default: fill = hover ? RGB(230,245,235) : RGB(255,255,255); border = RGB(90,170,120); txt = RGB(30,100,62); break;
    }
    roundedBox(dc, b->x, b->y, b->w, b->h, 10, fill, border, 2);
    drawText(dc, b->label, b->x + 4, b->y + 2, b->w - 8, b->h - 4,
             fs, FW_BOLD, txt, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

static void addBtn(int id, int x, int y, int w, int h, int style, const char *label) {
    if (g_btnCount >= BTN_MAX) return;
    g_btns[g_btnCount].id = id;
    g_btns[g_btnCount].x = x; g_btns[g_btnCount].y = y;
    g_btns[g_btnCount].w = w; g_btns[g_btnCount].h = h;
    g_btns[g_btnCount].style = style;
    strncpy(g_btns[g_btnCount].label, label ? label : "", sizeof(g_btns[g_btnCount].label) - 1);
    g_btns[g_btnCount].label[sizeof(g_btns[g_btnCount].label) - 1] = '\0';
    g_btnCount++;
}

/* 页面通用背景：管理员页面图片 + 半透明浅绿蒙层 */
static void drawPageBg(HDC dc, int bgImg, int adminBoost) {
    RECT rc = { 0, 0, WIN_W, WIN_H };
    FillRect(dc, &rc, (HBRUSH)GetStockObject(WHITE_BRUSH));
    if (bgImg >= 0 && g_img[bgImg].bmp) {
        drawImg(dc, bgImg, 0, 0, WIN_W, WIN_H);
        fillAlpha(dc, 0, 0, WIN_W, WIN_H, 246, 252, 246, 215);
    }
    /* 顶部标题栏 */
    roundedBox(dc, 0, 0, WIN_W, HEAD_H, 0, RGB(35, 118, 74), RGB(35, 118, 74), 1);
    int fs = adminBoost ? 24 : 22;
    drawText(dc, "环保知识竞赛问答系统", 26, 6, 620, HEAD_H - 12,
             fs, FW_BOLD, RGB(255, 255, 255), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
}

/* 管理员页面字体小幅度增大（+2） */
static int adminFont(int base) { return base + 2; }

/* 装饰图片小卡片：填充空白区域 */
static void drawDecor(HDC dc, int imgIdx, int x, int y, int w, int h, const char *caption) {
    drawImgFramed(dc, imgIdx, x, y, w, h);
    if (caption)
        drawText(dc, caption, x, y + h + 6, w, 26, 15, FW_NORMAL,
                 RGB(50, 110, 70), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
}

/* ==================== 题目卡片（右上角分类配图） ==================== */
static void drawQuestionCardContent(HDC dc, int x, int y, int w, int h,
                                    Question *q, int cur, int total,
                                    int showResult, char picked, int used,
                                    int fontSizeBoost, int revealChars) {
    roundedBox(dc, x, y, w, h, 16, RGB(255, 255, 255), RGB(110, 185, 135), 2);
    int pad = 22;
    int imgW = 176, imgH = 122;
    int imgX = x + w - imgW - pad;
    int imgY = y + 18;

    /* 右上方按题目类型显示对应图片 */
    drawImgFramed(dc, categoryImage(q->category), imgX, imgY, imgW, imgH);
    drawText(dc, q->category, imgX, imgY + imgH + 4, imgW, 24,
             14, FW_BOLD, RGB(40, 120, 75), DT_CENTER | DT_VCENTER | DT_SINGLELINE);

    int leftW = w - imgW - pad * 3;
    char hdr[96];
    sprintf(hdr, "第 %d / %d 题   ·   题号 %d", cur, total, q->id);
    drawText(dc, hdr, x + pad, y + 16, leftW, 34,
             adminFont(19) + fontSizeBoost, FW_BOLD, RGB(30, 110, 68),
             DT_LEFT | DT_VCENTER | DT_SINGLELINE);

    /* 题干：随动画逐字出现 */
    drawRevealedText(dc, q->stem, x + pad, y + 56, leftW - 10, 84,
                     adminFont(20) + fontSizeBoost, FW_BOLD, RGB(28, 48, 36),
                     DT_LEFT | DT_TOP | DT_WORDBREAK, &revealChars);

    /* 选项 */
    int optY = y + 152;
    int optH = 48;
    for (int i = 0; i < 4; i++) {
        if (strcmp(q->options[i], "—") == 0) continue;
        char line[160];
        sprintf(line, "%c. %s", 'A' + i, q->options[i]);
        int ox = x + pad, ow = leftW - 10;
        BOOL isPicked = showResult && picked == (char)('A' + i);
        BOOL isRight  = showResult && q->answer == (char)('A' + i);
        COLORREF fill = RGB(244, 250, 245), border = RGB(180, 215, 190), txt = RGB(35, 60, 45);
        if (isRight) { fill = RGB(220, 248, 228); border = RGB(45, 170, 90); txt = RGB(18, 110, 55); }
        else if (isPicked) { fill = RGB(255, 230, 230); border = RGB(220, 80, 80); txt = RGB(165, 35, 35); }
        roundedBox(dc, ox, optY, ow, optH, 8, fill, border, isRight || isPicked ? 2 : 1);
        drawRevealedText(dc, line, ox + 14, optY + 2, ow - 28, optH - 4,
                         adminFont(17) + fontSizeBoost, isRight || isPicked ? FW_BOLD : FW_NORMAL,
                         txt, DT_LEFT | DT_VCENTER | DT_SINGLELINE, &revealChars);
        optY += optH + 10;
    }

    /* 答题反馈 */
    if (showResult) {
        char fb[200];
        int ok = (used <= TIME_LIMIT && picked == q->answer);
        sprintf(fb, ok ? "✓ 回答正确！本题用时 %d 秒" : "✗ 回答错误，正确答案是 %c。本题用时 %d 秒",
                ok ? used : q->answer, ok ? used : used);
        roundedBox(dc, x + pad, y + h - 66, w - pad * 2, 46, 8,
                   ok ? RGB(226, 248, 232) : RGB(255, 238, 232),
                   ok ? RGB(60, 175, 100) : RGB(225, 130, 100), 1);
        drawText(dc, fb, x + pad + 12, y + h - 64, w - pad * 2 - 24, 42,
                 17, FW_BOLD, ok ? RGB(20, 115, 60) : RGB(175, 55, 40),
                 DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    }
}

/* ==================== 题目文字逐一展现动画 ==================== */
static void ensureCardBuffer(int w, int h) {
    if (g_cardBmp && g_cardW == w && g_cardH == h) return;
    if (g_cardBmp) { DeleteObject(g_cardBmp); g_cardBmp = NULL; }
    if (g_cardDC) { DeleteDC(g_cardDC); g_cardDC = NULL; }
    g_cardDC = CreateCompatibleDC(NULL);
    BITMAPINFO bmi;
    memset(&bmi, 0, sizeof(bmi));
    bmi.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
    bmi.bmiHeader.biWidth = w; bmi.bmiHeader.biHeight = -h;
    bmi.bmiHeader.biPlanes = 1; bmi.bmiHeader.biBitCount = 32;
    g_cardBmp = CreateDIBSection(g_cardDC, &bmi, DIB_RGB_COLORS, NULL, NULL, 0);
    SelectObject(g_cardDC, g_cardBmp);
    g_cardW = w; g_cardH = h;
}

static void drawQuestionReveal(HDC dc, int x, int y, int w, int h,
                               Question *q, int cur, int total,
                               int showResult, char picked, int used) {
    /* 按经过时间换算已展现的字符数；负数表示全部显示 */
    int revealChars = -1;
    if (g_revealActive) {
        DWORD elapsed = GetTickCount() - g_revealStart;
        if (elapsed >= REVEAL_TOTAL) {
            g_revealActive = 0;
        } else {
            int totalChars = questionRevealChars(q);
            revealChars = (int)(totalChars * (double)elapsed / REVEAL_TOTAL);
            if (revealChars > totalChars) revealChars = totalChars;
        }
    }

    CardKey key;
    key.q = q; key.w = w; key.h = h; key.cur = cur; key.total = total;
    key.showResult = showResult; key.picked = picked; key.used = used;
    key.fontSizeBoost = 0; key.revealChars = revealChars;
    if (!g_cardKeyValid || g_cardKey.q != key.q || g_cardKey.w != key.w ||
        g_cardKey.h != key.h || g_cardKey.cur != key.cur ||
        g_cardKey.total != key.total || g_cardKey.showResult != key.showResult ||
        g_cardKey.picked != key.picked || g_cardKey.used != key.used ||
        g_cardKey.fontSizeBoost != key.fontSizeBoost ||
        g_cardKey.revealChars != key.revealChars) {
        ensureCardBuffer(w, h);
        RECT rc = { 0, 0, w, h };
        FillRect(g_cardDC, &rc, (HBRUSH)GetStockObject(WHITE_BRUSH));
        drawQuestionCardContent(g_cardDC, 0, 0, w, h, q, cur, total,
                                showResult, picked, used, 0, revealChars);
        g_cardKey = key;
        g_cardKeyValid = 1;
    }
    BitBlt(dc, x, y, w, h, g_cardDC, 0, 0, SRCCOPY);
}

/* ==================== 进度条（随答题进度增长） ==================== */
static void drawProgressBar(HDC dc, int x, int y, int w, int h) {
    char label[96];
    sprintf(label, "答题进度  %d / %d", g_answered, g_quizCount);
    drawText(dc, label, x, y - 30, 300, 28, 16, FW_BOLD, RGB(30, 100, 62),
             DT_LEFT | DT_VCENTER | DT_SINGLELINE);
    char pct[32];
    sprintf(pct, "%d%%", (int)(g_progressShown * 100 + 0.5));
    drawText(dc, pct, x + w - 80, y - 30, 80, 28, 16, FW_BOLD, RGB(30, 100, 62),
             DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
    roundedBox(dc, x, y, w, h, h / 2, RGB(225, 238, 228), RGB(145, 195, 160), 1);
    int fillW = (int)(w * g_progressShown);
    if (fillW > 2) {
        roundedBox(dc, x, y, fillW, h, h / 2, RGB(46, 165, 98), RGB(35, 140, 80), 1);
        if (fillW < w - 6) {
            roundedBox(dc, x + fillW - 8, y + 2, 8, h - 4, 3,
                       RGB(160, 232, 185), RGB(160, 232, 185), 1);
        }
    }
}

/* ==================== 屏幕按钮布局 ==================== */
static void buildButtons(void) {
    g_btnCount = 0;
    switch (g_screen) {
    case SCR_MAIN:
        addBtn(1, 120, 260, 280, 54, 0, "管理员登录");
        addBtn(2, 120, 334, 280, 54, 1, "选手进入");
        addBtn(3, 120, 408, 280, 54, 1, "退出系统");
        break;
    case SCR_ADMIN_LOGIN:
        addBtn(10, 430, 430, 140, 48, 0, "确认登录");
        addBtn(11, 590, 430, 140, 48, 1, "返回");
        break;
    case SCR_ADMIN_MENU:
        addBtn(20, 130, 240, 330, 56, 0, "1. 题库管理");
        addBtn(21, 130, 316, 330, 56, 1, "2. 查看成绩排名");
        addBtn(22, 130, 392, 330, 56, 1, "0. 返回主菜单");
        break;
    case SCR_ADMIN_QMENU:
        addBtn(30, 130, 300, 330, 48, 0, "1. 添加题目");
        addBtn(31, 130, 358, 330, 48, 1, "2. 修改题目");
        addBtn(32, 130, 416, 330, 48, 1, "3. 删除题目");
        addBtn(33, 130, 474, 330, 48, 1, "4. 浏览题库");
        addBtn(34, 130, 532, 330, 48, 3, "0. 返回上级");
        break;
    case SCR_ADMIN_QLIST:
        addBtn(40, 130, 660, 130, 44, 1, "上一页");
        addBtn(41, 276, 660, 130, 44, 1, "下一页");
        addBtn(42, 640, 660, 140, 44, 0, "返回");
        break;
    case SCR_ADMIN_QEDIT:
        addBtn(50, 320, 645, 160, 48, 0, "保存题目");
        addBtn(51, 520, 645, 160, 48, 1, "取消");
        break;
    case SCR_ADMIN_QDEL:
        addBtn(60, 360, 470, 150, 48, 2, "确认删除");
        addBtn(61, 550, 470, 150, 48, 1, "取消");
        break;
    case SCR_RANKING:
        addBtn(70, 490, 670, 140, 44, 0, "返回");
        break;
    case SCR_PLAYER_NAME:
        addBtn(80, 430, 430, 140, 48, 0, "确认进入");
        addBtn(81, 590, 430, 140, 48, 1, "返回");
        break;
    case SCR_PLAYER_MENU:
        addBtn(90, 130, 250, 330, 56, 0, "1. 开始答题");
        addBtn(91, 130, 326, 330, 56, 1, "2. 查看成绩排名");
        addBtn(92, 130, 402, 330, 56, 1, "0. 返回主菜单");
        break;
    case SCR_QUIZ: {
        for (int i = 0; i < 4; i++) {
            Question *q = g_qs[g_quizIdx];
            if (!q || strcmp(q->options[i], "—") == 0) continue;
            char lab[8]; sprintf(lab, "%c", 'A' + i);
            addBtn(100 + i, 62 + i * 108, 620, 96, 46, 1, lab);
        }
        addBtn(104, 864, 620, 190, 46, 0,
               g_awaitNext ? (g_quizIdx + 1 >= g_quizCount ? "查看成绩" : "下一题") : "请作答");
        break;
    }
    case SCR_SAVE_SCORE:
        addBtn(110, 360, 560, 170, 54, 0, "保存成绩");
        addBtn(111, 590, 560, 170, 54, 1, "暂不保存");
        break;
    case SCR_NOTICE:
        addBtn(120, 480, 500, 160, 48, 0, "确定");
        break;
    }
}

/* ==================== 编辑框管理 ==================== */
static void clearEdits(void) {
    for (int i = 0; i < g_editCount; i++) if (g_hEdit[i]) DestroyWindow(g_hEdit[i]);
    g_editCount = 0;
}
static void addEdit(int x, int y, int w, int h, int maxLen, BOOL password, const char *init) {
    int i = g_editCount++;
    if (i >= EDIT_MAX) return;
    g_edits[i].id = EDIT_ID_BASE + i;
    g_edits[i].x = x; g_edits[i].y = y; g_edits[i].w = w; g_edits[i].h = h;
    g_edits[i].maxLen = maxLen; g_edits[i].password = password;
    g_hEdit[i] = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"",
        WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL | (password ? ES_PASSWORD : 0),
        x, y, w, h, g_hwnd, (HMENU)(INT_PTR)g_edits[i].id,
        (HINSTANCE)GetWindowLongPtrW(g_hwnd, GWLP_HINSTANCE), NULL);
    SendMessageW(g_hEdit[i], EM_SETLIMITTEXT, maxLen, 0);
    if (init && *init) {
        wchar_t w[256]; toW(init, w, 256);
        SetWindowTextW(g_hEdit[i], w);
    }
    HFONT f = CreateFontW(-19, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET,
        OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, CLEARTYPE_QUALITY,
        DEFAULT_PITCH | FF_SWISS, L"Microsoft YaHei");
    SendMessageW(g_hEdit[i], WM_SETFONT, (WPARAM)f, TRUE);
}

static void setupScreenEdits(void) {
    clearEdits();
    if (g_screen == SCR_ADMIN_LOGIN) {
        addEdit(430, 370, 300, 44, 31, TRUE, "");
    } else if (g_screen == SCR_PLAYER_NAME) {
        addEdit(430, 370, 300, 44, MAX_NAME - 1, FALSE, "");
    } else if (g_screen == SCR_ADMIN_QMENU) {
        char idbuf[32];
        if (g_delId > 0) sprintf(idbuf, "%d", g_delId); else idbuf[0] = '\0';
        addEdit(130, 246, 330, 40, 8, FALSE, idbuf);
    } else if (g_screen == SCR_ADMIN_QDEL) {
        char idbuf[32]; sprintf(idbuf, "%d", g_delId);
        addEdit(420, 370, 240, 44, 8, FALSE, idbuf);
    } else if (g_screen == SCR_ADMIN_QEDIT) {
        Question *q = NULL;
        if (g_editMode == 1) {
            char idbuf[32]; sprintf(idbuf, "%d", g_delId);
            q = findById(g_questions, g_delId);
            addEdit(450, 162, 160, 38, 8, FALSE, idbuf);
            SendMessageW(g_hEdit[0], EM_SETREADONLY, TRUE, 0);  /* 修改时题号不可变 */
        } else {
            addEdit(450, 162, 160, 38, 8, FALSE, "");
        }
        addEdit(450, 214, 390, 38, MAX_STEM - 1, FALSE, q ? q->stem : "");
        addEdit(450, 266, 390, 36, MAX_OPT - 1, FALSE, q ? q->options[0] : "");
        addEdit(450, 318, 390, 36, MAX_OPT - 1, FALSE, q ? q->options[1] : "");
        addEdit(450, 370, 390, 36, MAX_OPT - 1, FALSE, q ? q->options[2] : "");
        addEdit(450, 422, 390, 36, MAX_OPT - 1, FALSE, q ? q->options[3] : "");
        char ans[2] = { q ? q->answer : 'A', '\0' };
        addEdit(450, 474, 80, 36, 1, FALSE, ans);
        addEdit(660, 474, 180, 36, MAX_CATEGORY - 1, FALSE, q ? q->category : "");
    }
}

/* ==================== 屏幕绘制 ==================== */
static void paintScreen(HDC dc) {
    buildButtons();
    switch (g_screen) {
    case SCR_MAIN: {
        drawPageBg(dc, IMG_ECOLOGY, 0);
        drawText(dc, "绿色校园 · 环保同行", 120, 130, 460, 60,
                 34, FW_BOLD, RGB(25, 95, 55), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        drawText(dc, "纯 C 语言实现的环保知识竞赛答题平台", 120, 194, 460, 36,
                 17, FW_NORMAL, RGB(70, 115, 85), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        drawDecor(dc, IMG_HOLIDAY, 660, 130, 380, 290, "守护地球 · 从我做起");
        /* 下方类别缩略图 */
        int thumbs[5] = { IMG_GARBAGE, IMG_WATER, IMG_ENERGY, IMG_SUSTAIN, IMG_CLIMATE };
        for (int i = 0; i < 5; i++)
            drawImgFramed(dc, thumbs[i], 120 + i * 186, 510, 160, 110);
        break;
    }
    case SCR_ADMIN_LOGIN: {
        drawPageBg(dc, IMG_ADMIN_BG, 1);
        drawDecor(dc, IMG_GARBAGE, 90, 200, 280, 240, "垃圾分类 · 绿色生活");
        roundedBox(dc, 360, 200, 400, 320, 16, RGB(255,255,255), RGB(100,180,130), 2);
        drawText(dc, "管理员登录", 360, 228, 400, 48, adminFont(26), FW_BOLD,
                 RGB(28,105,62), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        drawText(dc, "请输入管理员口令：", 400, 322, 320, 36, adminFont(18), FW_NORMAL,
                 RGB(50,85,62), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        break;
    }
    case SCR_ADMIN_MENU: {
        drawPageBg(dc, IMG_ADMIN_BG, 1);
        roundedBox(dc, 95, 170, 400, 340, 16, RGB(255,255,255), RGB(100,180,130), 2);
        drawText(dc, "管理员菜单", 95, 190, 400, 48, adminFont(27), FW_BOLD,
                 RGB(28,105,62), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        drawDecor(dc, IMG_WATER, 580, 180, 420, 300, "珍惜水资源 · 保护水环境");
        drawImgFramed(dc, IMG_ECOLOGY, 580, 520, 200, 130);
        drawImgFramed(dc, IMG_SUSTAIN, 800, 520, 200, 130);
        break;
    }
    case SCR_ADMIN_QMENU: {
        drawPageBg(dc, IMG_ADMIN_BG, 1);
        roundedBox(dc, 95, 140, 400, 480, 16, RGB(255,255,255), RGB(100,180,130), 2);
        drawText(dc, "题库管理", 95, 155, 400, 44, adminFont(26), FW_BOLD,
                 RGB(28,105,62), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        drawText(dc, "输入要修改/删除的题号：", 130, 206, 330, 34, adminFont(16), FW_BOLD,
                 RGB(40,95,60), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        drawDecor(dc, IMG_GREENLIFE, 560, 190, 440, 305, "低碳出行 · 绿色生活");
        drawImgFramed(dc, IMG_POLLUTION, 560, 535, 212, 125);
        drawImgFramed(dc, IMG_HOLIDAY, 788, 535, 212, 125);
        break;
    }
    case SCR_ADMIN_QLIST: {
        drawPageBg(dc, IMG_ADMIN_BG, 1);
        drawText(dc, "浏览题库", 110, 100, 400, 42, adminFont(25), FW_BOLD,
                 RGB(28,105,62), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        drawDecor(dc, IMG_ECOLOGY, 900, 130, 175, 170, "生态保护");
        drawDecor(dc, IMG_ENERGY, 900, 350, 175, 170, "清洁能源");
        int count = 0; for (Question *p = g_questions; p; p = p->next) count++;
        int perPage = 4, totalPages = (count + perPage - 1) / perPage;
        if (totalPages < 1) totalPages = 1;
        if (g_listPage >= totalPages) g_listPage = totalPages - 1;
        Question *p = getByIndex(g_questions, g_listPage * perPage);
        int yy = 152;
        for (int i = 0; i < perPage && p; i++, p = p->next) {
            char hdr[128];
            sprintf(hdr, "题号 %d   ·   %s   ·   答案 %c", p->id, p->category, p->answer);
            roundedBox(dc, 110, yy, 765, 116, 10, RGB(255,255,255), RGB(150,205,168), 1);
            drawText(dc, hdr, 126, yy + 6, 520, 30, adminFont(16), FW_BOLD,
                     RGB(30,110,68), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            drawText(dc, p->stem, 126, yy + 38, 520, 68, adminFont(16), FW_NORMAL,
                     RGB(35,55,42), DT_LEFT | DT_TOP | DT_WORDBREAK);
            /* 每个题目右上方显示类别对应图片 */
            drawImgFramed(dc, categoryImage(p->category), 695, yy + 10, 130, 92);
            yy += 124;
        }
        char pg[64]; sprintf(pg, "第 %d / %d 页   共 %d 题", g_listPage + 1, totalPages, count);
        drawText(dc, pg, 440, 668, 180, 34, 16, FW_NORMAL, RGB(50,100,68),
                 DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        break;
    }
    case SCR_ADMIN_QEDIT: {
        drawPageBg(dc, IMG_ADMIN_BG, 1);
        drawText(dc, g_editMode ? "修改题目" : "添加题目", 120, 100, 400, 44,
                 adminFont(26), FW_BOLD, RGB(28,105,62), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        roundedBox(dc, 250, 140, 620, 490, 14, RGB(255,255,255), RGB(100,180,130), 2);
        const char *labels[] = {
            "题号：", "题干：", "选项 A：", "选项 B：", "选项 C：", "选项 D：",
            "正确答案(A-D)：", "类别："
        };
        int ly[] = { 166, 218, 270, 322, 374, 426, 478, 478 };
        int lx[] = { 270, 270, 270, 270, 270, 270, 270, 560 };
        int lw[] = { 170, 170, 170, 170, 170, 170, 170, 90 };
        for (int i = 0; i < 8; i++)
            drawText(dc, labels[i], lx[i], ly[i], lw[i], 36, adminFont(16), FW_BOLD,
                     RGB(40,95,60), DT_RIGHT | DT_VCENTER | DT_SINGLELINE);
        drawDecor(dc, IMG_GARBAGE, 900, 180, 175, 175, "垃圾分类");
        drawDecor(dc, IMG_SUSTAIN, 900, 400, 175, 175, "可持续发展");
        break;
    }
    case SCR_ADMIN_QDEL: {
        drawPageBg(dc, IMG_ADMIN_BG, 1);
        roundedBox(dc, 300, 210, 520, 330, 16, RGB(255,255,255), RGB(100,180,130), 2);
        drawText(dc, "删除题目", 300, 240, 520, 48, adminFont(26), FW_BOLD,
                 RGB(28,105,62), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        drawText(dc, "请输入要删除的题号：", 340, 320, 440, 36, adminFont(18), FW_NORMAL,
                 RGB(50,85,62), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        drawText(dc, "删除后不可恢复，请谨慎操作", 340, 420, 440, 32, 15, FW_NORMAL,
                 RGB(180,70,60), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        drawDecor(dc, IMG_POLLUTION, 90, 230, 175, 200, "垃圾分类");
        break;
    }
    case SCR_RANKING: {
        drawPageBg(dc, IMG_ADMIN_BG, 1);
        roundedBox(dc, 80, 110, 960, 540, 16, RGB(255,255,255), RGB(100,180,130), 2);
        drawText(dc, "成绩排行榜（同分并列名次）", 100, 126, 920, 46,
                 adminFont(25), FW_BOLD, RGB(28,105,62), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        roundedBox(dc, 100, 184, 920, 42, 6, RGB(220,242,228), RGB(150,205,168), 1);
        const char *cols[] = { "名次", "姓名", "得分", "答对", "用时(秒)", "答题日期" };
        int cx[] = { 120, 240, 450, 580, 710, 850 }, cw[] = { 90, 190, 100, 100, 120, 150 };
        for (int i = 0; i < 6; i++)
            drawText(dc, cols[i], cx[i], 186, cw[i], 38, 17, FW_BOLD,
                     RGB(28,100,60), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        sortScores(g_scores);
        int rank = 0, prev = -1, idx = 1, row = 0;
        for (Score *s = g_scores; s && row < 10; s = s->next, idx++, row++) {
            if (idx == 1 || s->score != prev) rank = idx;
            int ry = 234 + row * 38;
            if (row % 2 == 0) roundedBox(dc, 100, ry, 920, 36, 0, RGB(244,250,245), RGB(244,250,245), 0);
            char buf[32];
            sprintf(buf, "%d", rank);   drawText(dc, buf, cx[0], ry, cw[0], 36, 16, FW_BOLD, RGB(35,110,68), DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            drawText(dc, s->name, cx[1], ry, cw[1], 36, 16, FW_NORMAL, RGB(40,60,48), DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            sprintf(buf, "%d", s->score);    drawText(dc, buf, cx[2], ry, cw[2], 36, 16, FW_BOLD, RGB(25,100,60), DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            sprintf(buf, "%d/%d", s->correct, s->total); drawText(dc, buf, cx[3], ry, cw[3], 36, 16, FW_NORMAL, RGB(40,60,48), DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            sprintf(buf, "%d", s->duration); drawText(dc, buf, cx[4], ry, cw[4], 36, 16, FW_NORMAL, RGB(40,60,48), DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            drawText(dc, s->date, cx[5], ry, cw[5], 36, 16, FW_NORMAL, RGB(40,60,48), DT_CENTER|DT_VCENTER|DT_SINGLELINE);
            prev = s->score;
        }
        if (!g_scores)
            drawText(dc, "暂无成绩记录，快来参与答题吧！", 140, 340, 880, 60,
                     20, FW_NORMAL, RGB(100,140,112), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        drawDecor(dc, IMG_SUSTAIN, 100, 668, 130, 72, NULL);
        break;
    }
    case SCR_PLAYER_NAME: {
        /* 模仿管理员页面样式 */
        drawPageBg(dc, IMG_ADMIN_BG, 1);
        drawDecor(dc, IMG_GARBAGE, 90, 200, 280, 240, "垃圾分类 · 绿色生活");
        roundedBox(dc, 360, 200, 400, 320, 16, RGB(255,255,255), RGB(100,180,130), 2);
        drawText(dc, "选手登记", 360, 228, 400, 48, adminFont(26), FW_BOLD,
                 RGB(28,105,62), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        drawText(dc, "请输入您的姓名：", 400, 322, 320, 36, adminFont(18), FW_NORMAL,
                 RGB(50,85,62), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        break;
    }
    case SCR_PLAYER_MENU: {
        /* 模仿管理员菜单 */
        drawPageBg(dc, IMG_ADMIN_BG, 1);
        roundedBox(dc, 95, 170, 400, 340, 16, RGB(255,255,255), RGB(100,180,130), 2);
        drawText(dc, "选手菜单", 95, 190, 400, 48, adminFont(27), FW_BOLD,
                 RGB(28,105,62), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        drawText(dc, g_playerName, 95, 480, 400, 30, 16, FW_NORMAL,
                 RGB(50,100,68), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        drawDecor(dc, IMG_CLIMATE, 580, 180, 420, 300, "关注气候变化 · 守护蓝色星球");
        drawImgFramed(dc, IMG_HOLIDAY, 580, 520, 200, 130);
        drawImgFramed(dc, IMG_WATER, 800, 520, 200, 130);
        break;
    }
    case SCR_QUIZ: {
        /* 模仿管理员页面背景 */
        drawPageBg(dc, IMG_ADMIN_BG, 0);
        drawProgressBar(dc, 62, 108, WIN_W - 124, 22);
        Question *q = g_qs[g_quizIdx];
        if (!q) break;
        drawQuestionReveal(dc, 40, 150, WIN_W - 80, 450,
                           q, g_quizIdx + 1, g_quizCount,
                           g_awaitNext, g_ans[g_quizIdx], g_used[g_quizIdx]);
        /* 底部选项快捷按钮（可点击或键盘 A-D 作答） */
        if (!g_awaitNext) {
            drawText(dc, "请点击选项按钮或按键盘 A / B / C / D 作答", 510, 620, 330, 46,
                     16, FW_NORMAL, RGB(45,100,65), DT_LEFT | DT_VCENTER | DT_SINGLELINE);
        }
        for (int i = 0; i < g_btnCount; i++) {
            if (g_btns[i].id >= 100 && g_btns[i].id < 104)
                drawButton(dc, &g_btns[i], g_hoverBtn == g_btns[i].id);
        }
        drawButton(dc, &g_btns[g_btnCount - 1], g_hoverBtn == g_btns[g_btnCount - 1].id);
        break;
    }
    case SCR_SAVE_SCORE: {
        /* 美化后的成绩保存界面 */
        drawPageBg(dc, IMG_HOLIDAY, 0);
        drawImgFramed(dc, IMG_ECOLOGY, 90, 170, 240, 220);
        drawImgFramed(dc, IMG_SUSTAIN, 790, 170, 240, 220);
        roundedBox(dc, 340, 140, 440, 490, 20, RGB(255,255,255), RGB(60,165,105), 3);
        drawImgFramed(dc, IMG_HOLIDAY, 360, 158, 400, 100);
        drawText(dc, "答题完成 · 成绩确认", 360, 270, 400, 44, 26, FW_BOLD,
                 RGB(25,100,58), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        char s1[96], s2[96], s3[96];
        sprintf(s1, "选手：%s", g_playerName);
        sprintf(s2, "答对 %d / %d 题     得分 %d 分", g_correct, g_quizCount, g_lastScore);
        sprintf(s3, "总用时：%d 秒", g_lastDuration);
        drawText(dc, s1, 380, 330, 360, 34, 18, FW_NORMAL, RGB(50,85,62), DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        drawText(dc, s2, 370, 374, 380, 46, 22, FW_BOLD, RGB(20,120,65), DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        drawText(dc, s3, 380, 428, 360, 34, 17, FW_NORMAL, RGB(70,110,84), DT_CENTER|DT_VCENTER|DT_SINGLELINE);
        drawText(dc, "是否保存本次成绩到排行榜？", 370, 500, 380, 38, 17, FW_BOLD,
                 RGB(40,95,60), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        break;
    }
    case SCR_NOTICE: {
        drawPageBg(dc, IMG_ECOLOGY, 0);
        roundedBox(dc, 280, 240, 560, 320, 16, RGB(255,255,255), RGB(100,180,130), 2);
        drawText(dc, "系统提示", 280, 265, 560, 44, 24, FW_BOLD,
                 RGB(28,105,62), DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        drawText(dc, g_notice, 320, 330, 480, 140, 19, FW_NORMAL,
                 RGB(40,65,48), DT_CENTER | DT_VCENTER | DT_WORDBREAK);
        break;
    }
    }
    /* 统一绘制按钮（QUIZ 已单独绘制） */
    if (g_screen != SCR_QUIZ) {
        for (int i = 0; i < g_btnCount; i++)
            drawButton(dc, &g_btns[i], g_hoverBtn == g_btns[i].id);
    }
}

/* ==================== 屏幕切换与业务逻辑 ==================== */
static void showNotice(const char *msg, Screen back) {
    snprintf(g_notice, sizeof(g_notice), "%s", msg);
    g_backScreen = back;
    g_screen = SCR_NOTICE;
    setupScreenEdits();
    InvalidateRect(g_hwnd, NULL, TRUE);
}
static void gotoScreen(Screen s) {
    g_screen = s;
    g_hoverBtn = -1;
    setupScreenEdits();
    InvalidateRect(g_hwnd, NULL, TRUE);
}

static void startQuizFlow(void) {
    g_quizCount = randomSelect(g_questions, g_sel, QUIZ_NUM);
    if (g_quizCount == 0) { showNotice("题库为空，无法开始答题。", SCR_PLAYER_MENU); return; }
    for (int i = 0; i < g_quizCount; i++) g_qs[i] = getByIndex(g_questions, g_sel[i]);
    g_quizIdx = 0; g_correct = 0; g_answered = 0;
    g_awaitNext = 0; g_progressShown = 0.0;
    g_quizStart = time(NULL);
    g_qStart = time(NULL);
    g_revealStart = GetTickCount();
    g_revealActive = 1;
    g_cardKeyValid = 0;
    gotoScreen(SCR_QUIZ);
}

static void submitAnswer(int optIdx) {
    if (g_screen != SCR_QUIZ || g_awaitNext) return;
    Question *q = g_qs[g_quizIdx];
    char ans = (char)('A' + optIdx);
    int used = (int)difftime(time(NULL), g_qStart);
    g_ans[g_quizIdx] = ans;
    g_used[g_quizIdx] = used;
    if (used <= TIME_LIMIT && ans == q->answer) g_correct++;
    g_answered++;                 /* 进度条递增 */
    g_awaitNext = 1;
    g_cardKeyValid = 0;
    InvalidateRect(g_hwnd, NULL, TRUE);
}

static void nextQuestion(void) {
    if (!g_awaitNext) return;
    if (g_quizIdx + 1 >= g_quizCount) {
        g_lastScore = g_correct * SCORE_PER_Q;
        g_lastDuration = (int)difftime(time(NULL), g_quizStart);
        gotoScreen(SCR_SAVE_SCORE);
        return;
    }
    g_quizIdx++;
    g_awaitNext = 0;
    g_qStart = time(NULL);
    g_revealStart = GetTickCount();
    g_revealActive = 1;
    g_cardKeyValid = 0;
    InvalidateRect(g_hwnd, NULL, TRUE);
}

static void saveCurrentScore(void) {
    Score *rec = (Score*)calloc(1, sizeof(Score));
    if (!rec) { showNotice("内存不足，成绩未保存。", SCR_MAIN); return; }
    strncpy(rec->name, g_playerName, MAX_NAME - 1);
    rec->score = g_lastScore;
    rec->correct = g_correct;
    rec->total = g_quizCount;
    rec->duration = g_lastDuration;
    time_t t = time(NULL);
    strftime(rec->date, MAX_DATE, "%Y-%m-%d", localtime(&t));
    recordScore(&g_scores, rec);
    saveScores(g_scores);
    showNotice("成绩已保存，可在排行榜中查看！", SCR_MAIN);
}

static void handleButton(int id) {
    char buf[MAX_STEM];
    switch (g_screen) {
    case SCR_MAIN:
        if (id == 1) gotoScreen(SCR_ADMIN_LOGIN);
        else if (id == 2) gotoScreen(SCR_PLAYER_NAME);
        else if (id == 3) DestroyWindow(g_hwnd);
        break;
    case SCR_ADMIN_LOGIN:
        if (id == 10) {
            getEditUtf8(0, buf, sizeof(buf));
            if (strcmp(buf, ADMIN_PWD) == 0) gotoScreen(SCR_ADMIN_MENU);
            else showNotice("管理员口令错误，请重试！", SCR_ADMIN_LOGIN);
        } else if (id == 11) gotoScreen(SCR_MAIN);
        break;
    case SCR_ADMIN_MENU:
        if (id == 20) gotoScreen(SCR_ADMIN_QMENU);
        else if (id == 21) gotoScreen(SCR_RANKING);
        else if (id == 22) gotoScreen(SCR_MAIN);
        break;
    case SCR_ADMIN_QMENU:
        if (id == 30) { g_editMode = 0; gotoScreen(SCR_ADMIN_QEDIT); }
        else if (id == 31) {
            g_editMode = 1;
            getEditUtf8(0, buf, sizeof(buf));
            g_delId = atoi(buf);
            if (g_delId <= 0 || !findById(g_questions, g_delId)) {
                char msg[128];
                sprintf(msg, "未找到题号 %d 的题目，请先输入有效的题号。", g_delId);
                showNotice(msg, SCR_ADMIN_QMENU);
                break;
            }
            gotoScreen(SCR_ADMIN_QEDIT);
        }
        else if (id == 32) {
            getEditUtf8(0, buf, sizeof(buf));
            g_delId = atoi(buf);
            gotoScreen(SCR_ADMIN_QDEL);
        }
        else if (id == 33) { g_listPage = 0; gotoScreen(SCR_ADMIN_QLIST); }
        else if (id == 34) gotoScreen(SCR_ADMIN_MENU);
        break;
    case SCR_ADMIN_QLIST:
        if (id == 40) { if (g_listPage > 0) g_listPage--; InvalidateRect(g_hwnd, NULL, TRUE); }
        else if (id == 41) {
            int count = 0; for (Question *p = g_questions; p; p = p->next) count++;
            if ((g_listPage + 1) * 4 < count) g_listPage++;
            InvalidateRect(g_hwnd, NULL, TRUE);
        }
        else if (id == 42) gotoScreen(SCR_ADMIN_QMENU);
        break;
    case SCR_ADMIN_QEDIT:
        if (id == 51) { gotoScreen(SCR_ADMIN_QMENU); break; }
        if (id == 50) {
            char stem[MAX_STEM], o[4][MAX_OPT], cat[MAX_CATEGORY], ansTxt[8], idTxt[16];
            getEditUtf8(0, idTxt, sizeof(idTxt));
            getEditUtf8(1, stem, sizeof(stem));
            for (int i = 0; i < 4; i++) getEditUtf8(2 + i, o[i], sizeof(o[i]));
            getEditUtf8(6, ansTxt, sizeof(ansTxt));
            getEditUtf8(7, cat, sizeof(cat));
            int newId = atoi(idTxt);
            if (!stem[0] || !cat[0]) { showNotice("题干和类别不能为空！", g_screen); break; }
            char ans = (char)toupper((unsigned char)ansTxt[0]);
            if (ans < 'A' || ans > 'D') ans = 'A';
            Question *q;
            if (g_editMode == 0) {
                if (findById(g_questions, newId)) { showNotice("题号已存在，添加失败！", g_screen); break; }
                q = (Question*)calloc(1, sizeof(Question));
                q->id = newId; q->next = NULL;
                if (!g_questions) g_questions = q;
                else { Question *t = g_questions; while (t->next) t = t->next; t->next = q; }
            } else {
                q = findById(g_questions, g_delId);
                if (!q) { showNotice("未找到该题目！", SCR_ADMIN_QMENU); break; }
            }
            strncpy(q->stem, stem, MAX_STEM - 1);
            for (int i = 0; i < 4; i++) strncpy(q->options[i], o[i], MAX_OPT - 1);
            q->answer = ans;
            strncpy(q->category, cat, MAX_CATEGORY - 1);
            saveQuestions(g_questions);
            showNotice(g_editMode ? "题目修改成功！" : "题目添加成功！", SCR_ADMIN_QMENU);
        }
        break;
    case SCR_ADMIN_QDEL:
        if (id == 61) { gotoScreen(SCR_ADMIN_QMENU); break; }
        if (id == 60) {
            getEditUtf8(0, buf, sizeof(buf));
            int did = atoi(buf);
            Question *p = g_questions, *pre = NULL;
            while (p && p->id != did) { pre = p; p = p->next; }
            if (!p) { showNotice("未找到该题目，删除失败。", SCR_ADMIN_QMENU); break; }
            if (!pre) g_questions = p->next; else pre->next = p->next;
            free(p);
            saveQuestions(g_questions);
            showNotice("题目删除成功！", SCR_ADMIN_QMENU);
        }
        break;
    case SCR_RANKING:
        if (id == 70) gotoScreen(g_backScreen == SCR_PLAYER_MENU ? SCR_PLAYER_MENU : SCR_ADMIN_MENU);
        break;
    case SCR_PLAYER_NAME:
        if (id == 81) gotoScreen(SCR_MAIN);
        if (id == 80) {
            getEditUtf8(0, g_playerName, sizeof(g_playerName));
            if (!g_playerName[0]) { showNotice("请输入姓名后再进入！", SCR_PLAYER_NAME); break; }
            gotoScreen(SCR_PLAYER_MENU);
        }
        break;
    case SCR_PLAYER_MENU:
        if (id == 90) startQuizFlow();
        else if (id == 91) { g_backScreen = SCR_PLAYER_MENU; gotoScreen(SCR_RANKING); }
        else if (id == 92) gotoScreen(SCR_MAIN);
        break;
    case SCR_QUIZ:
        if (id >= 100 && id < 104) submitAnswer(id - 100);
        else if (id == 104 && g_awaitNext) nextQuestion();
        break;
    case SCR_SAVE_SCORE:
        if (id == 110) saveCurrentScore();
        else if (id == 111) showNotice("本次成绩未保存。", SCR_MAIN);
        break;
    case SCR_NOTICE:
        if (id == 120) gotoScreen(g_backScreen);
        break;
    }
}

/* ==================== 窗口过程 ==================== */
static LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
    case WM_CREATE:
        SetTimer(hwnd, 1, 30, NULL);
        return 0;
    case WM_TIMER: {
        /* 平滑推进进度条 */
        if (g_screen == SCR_QUIZ && g_quizCount > 0) {
            double target = (double)g_answered / g_quizCount;
            if (g_progressShown < target) {
                g_progressShown += 0.06;
                if (g_progressShown > target) g_progressShown = target;
                InvalidateRect(hwnd, NULL, FALSE);
            }
        }
        /* 逐字展现动画必须逐帧重绘 */
        if (g_screen == SCR_QUIZ && g_revealActive) {
            if (GetTickCount() - g_revealStart >= REVEAL_TOTAL)
                g_revealActive = 0;
            InvalidateRect(hwnd, NULL, FALSE);
        }
        return 0;
    }
    case WM_PAINT: {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(hwnd, &ps);
        /* 双缓冲防闪烁；缓存 DC/位图，避免每帧创建销毁 */
        if (!g_screenDC) {
            HDC screen = GetDC(NULL);
            g_screenDC = CreateCompatibleDC(screen);
            g_screenBmp = CreateCompatibleBitmap(screen, WIN_W, WIN_H);
            if (g_screenDC && g_screenBmp)
                g_screenOldBmp = SelectObject(g_screenDC, g_screenBmp);
            ReleaseDC(NULL, screen);
        }
        if (g_screenDC && g_screenBmp) {
            paintScreen(g_screenDC);
            BitBlt(dc, 0, 0, WIN_W, WIN_H, g_screenDC, 0, 0, SRCCOPY);
        } else {
            HDC mem = CreateCompatibleDC(dc);
            HBITMAP bmp = CreateCompatibleBitmap(dc, WIN_W, WIN_H);
            HGDIOBJ old = SelectObject(mem, bmp);
            paintScreen(mem);
            BitBlt(dc, 0, 0, WIN_W, WIN_H, mem, 0, 0, SRCCOPY);
            SelectObject(mem, old);
            DeleteObject(bmp);
            DeleteDC(mem);
        }
        EndPaint(hwnd, &ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        buildButtons();
        int h = -1;
        for (int i = 0; i < g_btnCount; i++)
            if (x >= g_btns[i].x && x <= g_btns[i].x + g_btns[i].w &&
                y >= g_btns[i].y && y <= g_btns[i].y + g_btns[i].h) { h = g_btns[i].id; break; }
        if (h != g_hoverBtn) { g_hoverBtn = h; InvalidateRect(hwnd, NULL, FALSE); }
        return 0;
    }
    case WM_LBUTTONUP: {
        int x = GET_X_LPARAM(lp), y = GET_Y_LPARAM(lp);
        buildButtons();
        for (int i = 0; i < g_btnCount; i++)
            if (x >= g_btns[i].x && x <= g_btns[i].x + g_btns[i].w &&
                y >= g_btns[i].y && y <= g_btns[i].y + g_btns[i].h) {
                handleButton(g_btns[i].id);
                break;
            }
        return 0;
    }
    case WM_KEYDOWN: {
        if (g_screen == SCR_QUIZ && !g_awaitNext) {
            int k = (int)wp;
            if (k >= 'A' && k <= 'D') { submitAnswer(k - 'A'); return 0; }
            if (k >= 'a' && k <= 'd') { submitAnswer(k - 'a'); return 0; }
        }
        if (g_screen == SCR_QUIZ && g_awaitNext && (wp == VK_RETURN || wp == VK_SPACE)) {
            nextQuestion(); return 0;
        }
        if (wp == VK_RETURN && (g_screen == SCR_ADMIN_LOGIN || g_screen == SCR_PLAYER_NAME)) {
            handleButton(g_screen == SCR_ADMIN_LOGIN ? 10 : 80); return 0;
        }
        if (wp == VK_ESCAPE) DestroyWindow(hwnd);
        return 0;
    }
    case WM_DESTROY:
        KillTimer(hwnd, 1);
        clearEdits();
        freeAllImages();
        if (g_cardBmp) DeleteObject(g_cardBmp);
        if (g_cardDC) DeleteDC(g_cardDC);
        if (g_alphaBmp) DeleteObject(g_alphaBmp);
        if (g_alphaDC) DeleteDC(g_alphaDC);
        for (int i = 0; i < g_fontCacheCount; i++)
            if (g_fontCache[i].font) DeleteObject(g_fontCache[i].font);
        if (g_screenOldBmp && g_screenDC) SelectObject(g_screenDC, g_screenOldBmp);
        if (g_screenBmp) DeleteObject(g_screenBmp);
        if (g_screenDC) DeleteDC(g_screenDC);
        saveQuestions(g_questions);
        saveScores(g_scores);
        freeQuestionList(g_questions);
        freeScoreList(g_scores);
        CoUninitialize();
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI WinMain(HINSTANCE hInst, HINSTANCE hPrev, LPSTR cmd, int show) {
    (void)hPrev; (void)cmd;
    CoInitialize(NULL);
    srand((unsigned)time(NULL));
    loadAllImages();
    g_questions = loadQuestions();
    g_scores = loadScores();

    WNDCLASSEXW wc;
    memset(&wc, 0, sizeof(wc));
    wc.cbSize = sizeof(wc);
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.hCursor = LoadCursor(NULL, IDC_ARROW);
    wc.hbrBackground = (HBRUSH)(COLOR_WINDOW + 1);
    wc.lpszClassName = L"EnvQuizGUI";
    RegisterClassExW(&wc);

    int sx = (GetSystemMetrics(SM_CXSCREEN) - WIN_W) / 2;
    int sy = (GetSystemMetrics(SM_CYSCREEN) - WIN_H) / 2;
    g_hwnd = CreateWindowExW(0, L"EnvQuizGUI", L"环保知识竞赛问答系统",
        WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
        sx, sy, WIN_W + 16, WIN_H + 39, NULL, NULL, hInst, NULL);
    if (!g_hwnd) { CoUninitialize(); return 1; }
    ShowWindow(g_hwnd, show);
    UpdateWindow(g_hwnd);

    MSG msg;
    while (GetMessageW(&msg, NULL, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return (int)msg.wParam;
}
