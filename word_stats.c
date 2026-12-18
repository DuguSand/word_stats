/*
 * 《C语言程序设计(强)》课程研讨报告 —— 选题：统计单词数量
 * 结构体数组版：单词统计与单词表管理系统
 *
 * 在保留原单词任务三项基本功能（大小写字母统计、大小写互换、英文单词计数）
 * 的基础上，用结构体数组保存单词记录：
 *
 *   Word       : 一个单词及其出现次数
 *   WordArray  : 用指针管理堆上的 Word 结构体数组（data / size / capacity）
 *
 * 菜单分两步：
 *   第一步：选择数据来源（手动输入一行 / 读取文本文件）；
 *   第二步：单词表管理（增加、删除、修改、查询、排序显示、统计），
 *           以及原有的统计功能（大小写统计与互换、单词数量、逐行明细、另存）。
 *
 * 所有数组都在堆区按需扩容，程序不使用全局变量；只依赖 ISO C11 标准库。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_WORD_LEN   64      /* 单个单词最大长度（含 '\0'） */
#define LINE_PRINT_MAX 20      /* 逐行明细最多显示的行数 */
#define PREVIEW_LEN    48      /* 逐行明细中内容预览的最大字节数 */
#define INIT_WORD_CAP  16      /* 单词表初始容量 */

/* 一个单词及其出现次数 */
typedef struct {
    char word[MAX_WORD_LEN];   /* 统一转换为小写后的单词 */
    int  count;                /* 出现次数 */
} Word;

/* 用指针管理堆上的单词结构体数组 */
typedef struct {
    Word *data;                /* 指向堆上的 Word 数组 */
    int   size;                /* 当前单词数 */
    int   capacity;            /* 当前容量 */
} WordArray;

/* 一行文本的分析结果 */
typedef struct {
    int   line_no;             /* 行号，从 1 开始 */
    long  char_count;          /* 字符数（按字节计） */
    int   upper_cnt;           /* 大写字母个数 */
    int   lower_cnt;           /* 小写字母个数 */
    int   word_cnt;            /* 英文单词个数 */
    char *raw;                 /* 原始行内容 */
    char *converted;           /* 大小写转换后的行内容 */
} LineStat;

/* 整篇文本的统计结果 */
typedef struct {
    LineStat *lines;
    int       line_count;
    int       line_cap;
    long long total_chars;
    long long total_upper;
    long long total_lower;
    long long total_words;
} TextStats;

/* 当前文本 */
typedef struct {
    char  *text;
    size_t length;
    size_t capacity;
    char  *source;             /* 文件路径；手动输入时为 NULL */
} Document;

/* ------------------------------------------------------------------ */
/* 输入辅助                                                            */
/* ------------------------------------------------------------------ */

static int read_line(FILE *fp, char **out)
{
    size_t cap = 256;
    size_t len = 0;
    char  *buf = (char *)malloc(cap);

    *out = NULL;
    if (buf == NULL) {
        return -1;
    }
    for (;;) {
        if (cap - len < 2) {
            char *tmp = (char *)realloc(buf, cap * 2);
            if (tmp == NULL) {
                free(buf);
                return -1;
            }
            buf = tmp;
            cap *= 2;
        }
        if (fgets(buf + len, (int)(cap - len), fp) == NULL) {
            if (len == 0) {
                free(buf);
                return feof(fp) ? 0 : -1;
            }
            break;
        }
        len += strlen(buf + len);
        if (len > 0 && buf[len - 1] == '\n') {
            len--;
            break;
        }
    }
    if (len > 0 && buf[len - 1] == '\r') {
        len--;
    }
    buf[len] = '\0';
    *out = buf;
    return 1;
}

static char *prompt_line(const char *prompt)
{
    char *line = NULL;

    printf("%s", prompt);
    fflush(stdout);
    if (read_line(stdin, &line) <= 0) {
        free(line);
        return NULL;
    }
    return line;
}

static void copy_text(char *dst, size_t size, const char *src)
{
    if (size == 0) {
        return;
    }
    snprintf(dst, size, "%s", src);
}

static int parse_int(const char *s, int *value)
{
    char *end = NULL;
    long v;

    if (s == NULL || s[0] == '\0') {
        return 0;
    }
    v = strtol(s, &end, 10);
    if (end == s || *end != '\0' || v < -100000 || v > 1000000) {
        return 0;
    }
    *value = (int)v;
    return 1;
}

/* ------------------------------------------------------------------ */
/* 字符判断与大小写转换                                                */
/* ------------------------------------------------------------------ */

static int is_upper_letter(unsigned char ch)
{
    return ch >= 'A' && ch <= 'Z';
}

static int is_lower_letter(unsigned char ch)
{
    return ch >= 'a' && ch <= 'z';
}

static int is_english_letter(unsigned char ch)
{
    return is_upper_letter(ch) || is_lower_letter(ch);
}

static char to_lower_letter(unsigned char ch)
{
    if (is_upper_letter(ch)) {
        return (char)(ch + ('a' - 'A'));
    }
    return (char)ch;
}

static void count_and_convert(const char *src, char *dst,
                              int *upper_cnt, int *lower_cnt)
{
    size_t i = 0;
    *upper_cnt = 0;
    *lower_cnt = 0;
    while (src[i] != '\0') {
        unsigned char ch = (unsigned char)src[i];
        if (is_upper_letter(ch)) {
            (*upper_cnt)++;
            dst[i] = (char)(ch + ('a' - 'A'));
        } else if (is_lower_letter(ch)) {
            (*lower_cnt)++;
            dst[i] = (char)(ch - ('a' - 'A'));
        } else {
            dst[i] = src[i];
        }
        i++;
    }
    dst[i] = '\0';
}

/* 把用户输入的单词规范化为小写；成功返回 1 */
static int normalize_word(const char *src, char *dst, size_t size)
{
    size_t n = strlen(src);
    size_t i;

    if (n == 0 || n >= size) {
        return 0;
    }
    for (i = 0; i < n; i++) {
        unsigned char ch = (unsigned char)src[i];
        if (!is_english_letter(ch)) {
            return 0;
        }
        dst[i] = to_lower_letter(ch);
    }
    dst[n] = '\0';
    return 1;
}

/* ------------------------------------------------------------------ */
/* 单词表：结构体数组的初始化、扩容、增删改查                          */
/* ------------------------------------------------------------------ */

static void wa_init(WordArray *a)
{
    a->data = NULL;
    a->size = 0;
    a->capacity = 0;
}

static void wa_free(WordArray *a)
{
    free(a->data);
    a->data = NULL;
    a->size = 0;
    a->capacity = 0;
}

static int wa_reserve(WordArray *a, int need)
{
    int cap;
    Word *p;

    if (need <= a->capacity) {
        return 1;
    }
    cap = a->capacity > 0 ? a->capacity : INIT_WORD_CAP;
    while (cap < need) {
        cap *= 2;
    }
    p = (Word *)realloc(a->data, (size_t)cap * sizeof(Word));
    if (p == NULL) {
        return 0;
    }
    a->data = p;
    a->capacity = cap;
    return 1;
}

static int wa_find(const WordArray *a, const char *word)
{
    int i;
    for (i = 0; i < a->size; i++) {
        if (strcmp(a->data[i].word, word) == 0) {
            return i;
        }
    }
    return -1;
}

/* 分析文本时使用：存在则次数累加，不存在则追加到尾部 */
static int wa_add_count(WordArray *a, const char *word, int count)
{
    int idx = wa_find(a, word);
    if (idx >= 0) {
        a->data[idx].count += count;
        return 1;
    }
    if (!wa_reserve(a, a->size + 1)) {
        return 0;
    }
    copy_text(a->data[a->size].word, MAX_WORD_LEN, word);
    a->data[a->size].count = count;
    a->size++;
    return 1;
}

static int wa_delete_at(WordArray *a, int index)
{
    if (index < 0 || index >= a->size) {
        return 0;
    }
    memmove(a->data + index, a->data + index + 1,
            (size_t)(a->size - index - 1) * sizeof(Word));
    a->size--;
    return 1;
}

static int wa_delete_word(WordArray *a, const char *word)
{
    int idx = wa_find(a, word);
    if (idx < 0) {
        return 0;
    }
    return wa_delete_at(a, idx);
}

static long long wa_total(const WordArray *a)
{
    int i;
    long long total = 0;
    for (i = 0; i < a->size; i++) {
        total += a->data[i].count;
    }
    return total;
}

static int cmp_word_asc(const void *p, const void *q)
{
    const Word *x = (const Word *)p;
    const Word *y = (const Word *)q;
    return strcmp(x->word, y->word);
}

static int cmp_count_desc(const void *p, const void *q)
{
    const Word *x = (const Word *)p;
    const Word *y = (const Word *)q;

    if (x->count < y->count) {
        return 1;
    }
    if (x->count > y->count) {
        return -1;
    }
    return strcmp(x->word, y->word);
}

static void wa_sort_by_word(WordArray *a)
{
    if (a->size > 1) {
        qsort(a->data, (size_t)a->size, sizeof(Word), cmp_word_asc);
    }
}

static void wa_sort_by_count(WordArray *a)
{
    if (a->size > 1) {
        qsort(a->data, (size_t)a->size, sizeof(Word), cmp_count_desc);
    }
}

static void wa_display(const WordArray *a)
{
    int i;

    if (a->size == 0) {
        printf("单词表为空。\n");
        return;
    }
    printf("\n当前共有 %d 个不同单词：\n", a->size);
    printf(" 序号  单词                       出现次数\n");
    printf(" ----  ------------------------  --------\n");
    for (i = 0; i < a->size; i++) {
        printf(" %4d  %-24s  %8d\n",
               i + 1, a->data[i].word, a->data[i].count);
    }
}

static void print_table_stats(const WordArray *a)
{
    int i;
    int max_idx;
    long long total;
    double avg;

    if (a->size == 0) {
        printf("单词表为空，无法统计。\n");
        return;
    }
    total = wa_total(a);
    avg = (double)total / a->size;
    max_idx = 0;
    for (i = 1; i < a->size; i++) {
        if (a->data[i].count > a->data[max_idx].count) {
            max_idx = i;
        }
    }

    printf("\n================ 单词表统计 ================\n");
    printf("  不同单词数  ：%d\n", a->size);
    printf("  单词总次数  ：%lld\n", total);
    printf("  平均次数    ：%.2f\n", avg);
    printf("  最高频单词  ：%s（%d 次）\n",
           a->data[max_idx].word, a->data[max_idx].count);
    printf("  只出现 1 次的单词数：");
    {
        int once = 0;
        for (i = 0; i < a->size; i++) {
            if (a->data[i].count == 1) {
                once++;
            }
        }
        printf("%d\n", once);
    }
}

/* ------------------------------------------------------------------ */
/* 文本统计结构                                                        */
/* ------------------------------------------------------------------ */

static void text_stats_init(TextStats *st)
{
    memset(st, 0, sizeof(*st));
}

static void text_stats_free(TextStats *st)
{
    int i;
    for (i = 0; i < st->line_count; i++) {
        free(st->lines[i].raw);
        free(st->lines[i].converted);
    }
    free(st->lines);
    text_stats_init(st);
}

static int ensure_line_capacity(TextStats *st)
{
    if (st->line_count < st->line_cap) {
        return 0;
    }
    {
        int new_cap = st->line_cap > 0 ? st->line_cap * 2 : 16;
        LineStat *tmp = (LineStat *)realloc(st->lines,
                                            (size_t)new_cap * sizeof(LineStat));
        if (tmp == NULL) {
            return -1;
        }
        st->lines = tmp;
        st->line_cap = new_cap;
    }
    return 0;
}

/* 双状态扫描一行，把单词加入单词表；返回本行单词数，失败返回 -1 */
static int collect_words(WordArray *wa, const char *src)
{
    char token[MAX_WORD_LEN];
    int  tlen = 0;
    int  in_word = 0;
    int  word_cnt = 0;
    size_t i;

    for (i = 0; src[i] != '\0'; i++) {
        unsigned char ch = (unsigned char)src[i];
        if (is_english_letter(ch)) {
            if (!in_word) {
                in_word = 1;
                tlen = 0;
            }
            if (tlen < MAX_WORD_LEN - 1) {
                token[tlen++] = to_lower_letter(ch);
            }
        } else if (in_word) {
            token[tlen] = '\0';
            if (!wa_add_count(wa, token, 1)) {
                return -1;
            }
            word_cnt++;
            in_word = 0;
        }
    }
    if (in_word) {
        token[tlen] = '\0';
        if (!wa_add_count(wa, token, 1)) {
            return -1;
        }
        word_cnt++;
    }
    return word_cnt;
}

static int add_line_range(TextStats *st, WordArray *wa,
                          const char *text, size_t len)
{
    LineStat *ln;
    size_t i;

    if (ensure_line_capacity(st) != 0) {
        return 0;
    }
    ln = &st->lines[st->line_count];
    ln->raw = (char *)malloc(len + 1);
    ln->converted = (char *)malloc(len + 1);
    if (ln->raw == NULL || ln->converted == NULL) {
        free(ln->raw);
        free(ln->converted);
        ln->raw = NULL;
        ln->converted = NULL;
        return 0;
    }
    memcpy(ln->raw, text, len);
    ln->raw[len] = '\0';
    while (len > 0 && ln->raw[len - 1] == '\r') {
        ln->raw[--len] = '\0';
    }
    st->line_count++;
    ln->line_no = st->line_count;
    ln->char_count = (long)len;
    count_and_convert(ln->raw, ln->converted, &ln->upper_cnt, &ln->lower_cnt);
    ln->word_cnt = collect_words(wa, ln->raw);
    if (ln->word_cnt < 0) {
        return 0;
    }
    st->total_chars += ln->char_count;
    st->total_upper += ln->upper_cnt;
    st->total_lower += ln->lower_cnt;
    st->total_words += ln->word_cnt;
    (void)i;
    return 1;
}

/* ------------------------------------------------------------------ */
/* 文本（Document）的载入                                              */
/* ------------------------------------------------------------------ */

static void doc_init(Document *doc)
{
    doc->text = (char *)malloc(1);
    doc->length = 0;
    doc->capacity = doc->text != NULL ? 1 : 0;
    doc->source = NULL;
    if (doc->text != NULL) {
        doc->text[0] = '\0';
    }
}

static void doc_free(Document *doc)
{
    free(doc->text);
    free(doc->source);
    doc->text = NULL;
    doc->source = NULL;
    doc->length = 0;
    doc->capacity = 0;
}

static int doc_reserve(Document *doc, size_t need)
{
    size_t cap;
    char *tmp;

    if (need <= doc->capacity) {
        return 0;
    }
    cap = doc->capacity > 0 ? doc->capacity : 1;
    while (cap < need) {
        cap *= 2;
    }
    tmp = (char *)realloc(doc->text, cap);
    if (tmp == NULL) {
        return -1;
    }
    doc->text = tmp;
    doc->capacity = cap;
    return 0;
}

static int doc_set(Document *doc, const char *data, size_t len)
{
    if (doc_reserve(doc, len + 1) != 0) {
        return -1;
    }
    memcpy(doc->text, data, len);
    doc->text[len] = '\0';
    doc->length = len;
    return 0;
}

static int doc_load_file(Document *doc, const char *path)
{
    FILE *fp = fopen(path, "rb");
    size_t cap = 8192;
    size_t len = 0;
    char  *buf;

    if (fp == NULL) {
        fprintf(stderr, "错误：无法打开文件“%s”。\n", path);
        return -1;
    }
    buf = (char *)malloc(cap);
    if (buf == NULL) {
        fclose(fp);
        fprintf(stderr, "错误：内存不足。\n");
        return -1;
    }
    for (;;) {
        size_t n;
        if (len + 4096 + 1 > cap) {
            size_t new_cap = cap * 2;
            char *tmp = (char *)realloc(buf, new_cap);
            if (tmp == NULL) {
                free(buf);
                fclose(fp);
                fprintf(stderr, "错误：内存不足。\n");
                return -1;
            }
            buf = tmp;
            cap = new_cap;
        }
        n = fread(buf + len, 1, 4096, fp);
        len += n;
        if (n < 4096) {
            if (ferror(fp)) {
                free(buf);
                fclose(fp);
                fprintf(stderr, "错误：读取文件“%s”失败。\n", path);
                return -1;
            }
            break;
        }
    }
    fclose(fp);
    if (len >= 3 && (unsigned char)buf[0] == 0xEF &&
        (unsigned char)buf[1] == 0xBB && (unsigned char)buf[2] == 0xBF) {
        memmove(buf, buf + 3, len - 3);
        len -= 3;
    }
    buf[len] = '\0';
    if (doc_set(doc, buf, len) != 0) {
        free(buf);
        fprintf(stderr, "错误：内存不足。\n");
        return -1;
    }
    free(buf);
    free(doc->source);
    doc->source = (char *)malloc(strlen(path) + 1);
    if (doc->source != NULL) {
        strcpy(doc->source, path);
    }
    return 0;
}

/* 把整篇文本拆成行，构建 TextStats 和 WordArray */
static int analyze_document(const Document *doc, TextStats *st, WordArray *wa)
{
    size_t i;
    size_t start = 0;

    text_stats_init(st);
    wa_init(wa);
    for (i = 0; i < doc->length; i++) {
        if (doc->text[i] == '\n') {
            if (!add_line_range(st, wa, doc->text + start, i - start)) {
                text_stats_free(st);
                wa_free(wa);
                return 0;
            }
            start = i + 1;
        }
    }
    if (start < doc->length) {
        if (!add_line_range(st, wa, doc->text + start,
                            doc->length - start)) {
            text_stats_free(st);
            wa_free(wa);
            return 0;
        }
    }
    return 1;
}

/* ------------------------------------------------------------------ */
/* 统计结果输出                                                        */
/* ------------------------------------------------------------------ */

static void print_line_result(const LineStat *ln)
{
    printf("\n-------------------- 第 %d 行 --------------------\n", ln->line_no);
    printf("原始字符串　：%s\n", ln->raw);
    printf("大写字母个数：%d\n", ln->upper_cnt);
    printf("小写字母个数：%d\n", ln->lower_cnt);
    printf("大小写转换后：%s\n", ln->converted);
    printf("英文单词数量：%d\n", ln->word_cnt);
}

static void print_preview(const char *text)
{
    size_t len = strlen(text);
    size_t cut = len;

    if (len > PREVIEW_LEN) {
        cut = PREVIEW_LEN;
        while (cut > 0 && ((unsigned char)text[cut] & 0xC0) == 0x80) {
            cut--;
        }
    }
    fwrite(text, 1, cut, stdout);
    if (cut < len) {
        printf("...");
    }
}

static void print_text_summary(const TextStats *st, const char *label)
{
    printf("\n================ 文本统计汇总 ================\n");
    printf("  数据来源　　　：%s\n", label);
    printf("  总行数　　　　：%d\n", st->line_count);
    printf("  总字符数(字节)：%lld\n", st->total_chars);
    printf("  大写字母总数　：%lld\n", st->total_upper);
    printf("  小写字母总数　：%lld\n", st->total_lower);
    printf("  英文单词总数　：%lld\n", st->total_words);
}

static void print_line_table(const TextStats *st)
{
    int i;
    int n;

    if (st->line_count == 0) {
        printf("\n（空内容，没有可显示的逐行明细。）\n");
        return;
    }
    n = st->line_count < LINE_PRINT_MAX ? st->line_count : LINE_PRINT_MAX;
    printf("\n----------------- 逐行明细（前 %d 行）-----------------\n", n);
    printf("  行号  字符数  大写  小写  单词  内容\n");
    printf("  ----  ------  ----  ----  ----  --------------------------------\n");
    for (i = 0; i < n; i++) {
        const LineStat *ln = &st->lines[i];
        printf("  %4d  %6ld  %4d  %4d  %4d  ", ln->line_no,
               ln->char_count, ln->upper_cnt, ln->lower_cnt, ln->word_cnt);
        print_preview(ln->raw);
        printf("\n");
    }
    if (st->line_count > n) {
        printf("  ……（其余 %d 行略）\n", st->line_count - n);
    }
}

static int save_converted(const TextStats *st, const char *path)
{
    FILE *fp = fopen(path, "wb");
    int i;

    if (fp == NULL) {
        fprintf(stderr, "错误：无法创建输出文件“%s”。\n", path);
        return -1;
    }
    for (i = 0; i < st->line_count; i++) {
        fputs(st->lines[i].converted, fp);
        fputc('\n', fp);
    }
    if (fclose(fp) != 0) {
        fprintf(stderr, "错误：写入输出文件“%s”失败。\n", path);
        return -1;
    }
    return 0;
}

/* ------------------------------------------------------------------ */
/* 单词表管理菜单                                                      */
/* ------------------------------------------------------------------ */

static int read_count_value(const char *prompt, int *value)
{
    char *line = prompt_line(prompt);
    int v;

    if (line == NULL) {
        return 0;
    }
    if (!parse_int(line, &v) || v < 1 || v > 1000000) {
        printf("次数应为 1~1000000 的整数。\n");
        free(line);
        return 0;
    }
    free(line);
    *value = v;
    return 1;
}

static void menu_add_word(WordArray *a)
{
    char *line;
    char word[MAX_WORD_LEN];
    int count;

    printf("\n===== 1. 增加单词 =====\n");
    line = prompt_line("请输入要增加的单词（仅英文字母）：\n> ");
    if (line == NULL) {
        return;
    }
    if (!normalize_word(line, word, sizeof(word))) {
        printf("单词只能由英文字母组成，长度不超过 %d。\n", MAX_WORD_LEN - 1);
        free(line);
        return;
    }
    free(line);
    if (wa_find(a, word) >= 0) {
        printf("单词“%s”已存在；如需修改次数请使用“修改单词”。\n", word);
        return;
    }
    if (!read_count_value("请输入出现次数（1~1000000）：\n> ", &count)) {
        return;
    }
    if (!wa_reserve(a, a->size + 1)) {
        printf("内存不足，增加失败。\n");
        return;
    }
    copy_text(a->data[a->size].word, MAX_WORD_LEN, word);
    a->data[a->size].count = count;
    a->size++;
    printf("已增加单词“%s”，出现次数 %d。\n", word, count);
}

static void menu_delete_word(WordArray *a)
{
    for (;;) {
        char *choice;

        printf("\n===== 2. 删除单词 =====\n");
        printf("  1. 按单词删除\n");
        printf("  2. 按位置删除\n");
        printf("  0. 返回\n");
        choice = prompt_line("请选择：");
        if (choice == NULL) {
            return;
        }
        if (choice[0] == '0') {
            free(choice);
            return;
        }
        if (choice[0] == '1') {
            char *line;
            char word[MAX_WORD_LEN];
            free(choice);
            line = prompt_line("请输入要删除的单词：\n> ");
            if (line == NULL) {
                return;
            }
            if (!normalize_word(line, word, sizeof(word))) {
                printf("单词只能由英文字母组成。\n");
            } else if (!wa_delete_word(a, word)) {
                printf("单词表中没有“%s”。\n", word);
            } else {
                printf("已删除单词“%s”。\n", word);
            }
            free(line);
        } else if (choice[0] == '2') {
            char *line;
            int pos;
            free(choice);
            line = prompt_line("请输入要删除的位置（从 1 开始）：\n> ");
            if (line == NULL) {
                return;
            }
            if (!parse_int(line, &pos) || pos < 1 || pos > a->size) {
                printf("位置无效。\n");
            } else if (wa_delete_at(a, pos - 1)) {
                printf("已删除第 %d 个单词。\n", pos);
            }
            free(line);
        } else {
            printf("无效的选择。\n");
            free(choice);
        }
    }
}

static void menu_modify_word(WordArray *a)
{
    char *line;
    char old_word[MAX_WORD_LEN];
    char new_word[MAX_WORD_LEN];
    char answer[MAX_WORD_LEN];
    int idx;
    int count;

    printf("\n===== 3. 修改单词 =====\n");
    line = prompt_line("请输入要修改的单词：\n> ");
    if (line == NULL) {
        return;
    }
    if (!normalize_word(line, old_word, sizeof(old_word))) {
        printf("单词只能由英文字母组成。\n");
        free(line);
        return;
    }
    free(line);
    idx = wa_find(a, old_word);
    if (idx < 0) {
        printf("单词表中没有“%s”。\n", old_word);
        return;
    }
    printf("当前记录：单词“%s”，出现次数 %d。\n",
           a->data[idx].word, a->data[idx].count);

    line = prompt_line("请输入新单词（直接回车保持不变）：\n> ");
    if (line == NULL) {
        return;
    }
    if (line[0] != '\0') {
        if (!normalize_word(line, new_word, sizeof(new_word))) {
            printf("新单词无效，单词拼写保持不变。\n");
        } else if (strcmp(new_word, old_word) != 0 &&
                   wa_find(a, new_word) >= 0) {
            printf("单词“%s”已存在，不能改为重复单词。\n", new_word);
        } else {
            copy_text(a->data[idx].word, MAX_WORD_LEN, new_word);
            printf("单词已改为“%s”。\n", new_word);
        }
    }
    free(line);

    printf("请输入新次数（直接回车保持不变）：\n> ");
    line = prompt_line("");
    if (line == NULL) {
        return;
    }
    if (line[0] != '\0') {
        if (!parse_int(line, &count) || count < 1 || count > 1000000) {
            printf("次数无效，保持原值。\n");
        } else {
            a->data[idx].count = count;
            printf("出现次数已改为 %d。\n", count);
        }
    }
    free(line);
    (void)answer;
}

static void menu_query_word(const WordArray *a)
{
    char *line;
    char word[MAX_WORD_LEN];
    int idx;

    printf("\n===== 4. 查询单词 =====\n");
    line = prompt_line("请输入要查询的单词：\n> ");
    if (line == NULL) {
        return;
    }
    if (!normalize_word(line, word, sizeof(word))) {
        printf("单词只能由英文字母组成。\n");
        free(line);
        return;
    }
    free(line);
    idx = wa_find(a, word);
    if (idx < 0) {
        printf("单词表中没有“%s”。\n", word);
    } else {
        printf("找到第 %d 个单词：“%s”，出现次数 %d。\n",
               idx + 1, a->data[idx].word, a->data[idx].count);
    }
}

static void menu_show_words(WordArray *a)
{
    for (;;) {
        char *choice;

        printf("\n===== 5. 显示单词表 =====\n");
        printf("  1. 按频次降序显示\n");
        printf("  2. 按单词升序显示\n");
        printf("  3. 按当前顺序显示\n");
        printf("  0. 返回\n");
        choice = prompt_line("请选择：");
        if (choice == NULL) {
            return;
        }
        if (choice[0] == '0') {
            free(choice);
            return;
        }
        if (choice[0] == '1') {
            wa_sort_by_count(a);
            wa_display(a);
        } else if (choice[0] == '2') {
            wa_sort_by_word(a);
            wa_display(a);
        } else if (choice[0] == '3') {
            wa_display(a);
        } else {
            printf("无效的选择。\n");
        }
        free(choice);
    }
}

/* 原统计功能子菜单 */
static void menu_original(const TextStats *st, const char *label)
{
    for (;;) {
        char *choice;

        printf("\n===== 7. 原统计功能 =====\n");
        printf("  1. 大小写字母统计与大小写互换（逐行）\n");
        printf("  2. 英文单词数量\n");
        printf("  3. 全文汇总与逐行明细\n");
        printf("  4. 另存大小写转换后的全文\n");
        printf("  0. 返回\n");
        choice = prompt_line("请选择：");
        if (choice == NULL) {
            return;
        }
        if (choice[0] == '0') {
            free(choice);
            return;
        }
        if (choice[0] == '1') {
            int i;
            int n = st->line_count < LINE_PRINT_MAX ?
                    st->line_count : LINE_PRINT_MAX;
            printf("\n大写字母总数：%lld　小写字母总数：%lld\n",
                   st->total_upper, st->total_lower);
            for (i = 0; i < n; i++) {
                print_line_result(&st->lines[i]);
            }
            if (st->line_count > n) {
                printf("\n……（其余 %d 行略）\n", st->line_count - n);
            }
        } else if (choice[0] == '2') {
            printf("\n英文单词总数：%lld\n", st->total_words);
        } else if (choice[0] == '3') {
            print_text_summary(st, label);
            print_line_table(st);
        } else if (choice[0] == '4') {
            char *path = prompt_line(
                "\n请输入保存路径（直接回车保存为 converted.txt）：\n> ");
            const char *target;
            if (path == NULL) {
                free(choice);
                continue;
            }
            target = path[0] != '\0' ? path : "converted.txt";
            if (save_converted(st, target) == 0) {
                printf("大小写转换后的全文已保存到：%s\n", target);
            }
            free(path);
        } else {
            printf("无效的选择。\n");
        }
        free(choice);
    }
}

/* ------------------------------------------------------------------ */
/* 两级菜单                                                            */
/* ------------------------------------------------------------------ */

static void menu_data(Document *doc)
{
    TextStats st;
    WordArray wa;
    int ok;
    const char *label;

    ok = analyze_document(doc, &st, &wa);
    if (!ok) {
        fprintf(stderr, "错误：分析文本失败（内存不足）。\n");
        return;
    }
    label = doc->source != NULL ? doc->source : "手动输入";

    for (;;) {
        char *choice;

        printf("\n============ 第二步：单词表管理 ============\n");
        printf("  数据来源：%s\n", label);
        printf("  文本长度：%zu 字节\n", doc->length);
        printf("  单词表　：%d 个不同单词，共 %lld 次\n",
               wa.size, wa_total(&wa));
        printf("  1. 增加单词\n");
        printf("  2. 删除单词\n");
        printf("  3. 修改单词\n");
        printf("  4. 查询单词\n");
        printf("  5. 显示单词表（可选排序）\n");
        printf("  6. 单词表统计\n");
        printf("  7. 原统计功能（大小写 / 单词数量 / 明细 / 另存）\n");
        printf("  0. 退出（返回数据来源选择）\n");
        choice = prompt_line("请选择：");
        if (choice == NULL) {
            break;
        }
        switch (choice[0]) {
        case '0':
            free(choice);
            text_stats_free(&st);
            wa_free(&wa);
            return;
        case '1':
            free(choice);
            menu_add_word(&wa);
            break;
        case '2':
            free(choice);
            menu_delete_word(&wa);
            break;
        case '3':
            free(choice);
            menu_modify_word(&wa);
            break;
        case '4':
            free(choice);
            menu_query_word(&wa);
            break;
        case '5':
            free(choice);
            menu_show_words(&wa);
            break;
        case '6':
            free(choice);
            print_table_stats(&wa);
            break;
        case '7':
            free(choice);
            menu_original(&st, label);
            break;
        default:
            printf("无效的选择。\n");
            free(choice);
            break;
        }
    }
    text_stats_free(&st);
    wa_free(&wa);
}

static int menu_source(Document *doc)
{
    for (;;) {
        char *choice;

        printf("\n============ 第一步：选择数据来源 ============\n");
        printf("  1. 手动输入一行\n");
        printf("  2. 读取文本文件\n");
        printf("  0. 退出程序\n");
        choice = prompt_line("请选择：");
        if (choice == NULL) {
            return 0;
        }
        if (choice[0] == '0') {
            free(choice);
            return 0;
        } else if (choice[0] == '1') {
            char *line;
            free(choice);
            line = prompt_line("请输入一行任意字符：\n> ");
            if (line == NULL) {
                return 0;
            }
            doc_free(doc);
            doc_init(doc);
            if (doc_set(doc, line, strlen(line)) != 0) {
                fprintf(stderr, "错误：内存不足。\n");
                free(line);
                continue;
            }
            free(line);
            return 1;
        } else if (choice[0] == '2') {
            char *path;
            free(choice);
            path = prompt_line("请输入要读取的文件路径：\n> ");
            if (path == NULL) {
                return 0;
            }
            doc_free(doc);
            doc_init(doc);
            if (doc_load_file(doc, path) == 0) {
                free(path);
                return 1;
            }
            free(path);
        } else {
            printf("无效的选择。\n");
            free(choice);
        }
    }
}

int main(void)
{
    Document doc;

    doc_init(&doc);
    if (doc.text == NULL) {
        fprintf(stderr, "错误：内存不足，程序无法启动。\n");
        return 1;
    }

    printf("==================================================\n");
    printf("        单词统计与单词表管理系统（结构体数组）\n");
    printf("==================================================\n");

    while (menu_source(&doc)) {
        menu_data(&doc);
    }

    doc_free(&doc);
    printf("\n感谢使用，程序已结束。\n");
    return 0;
}
