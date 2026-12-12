/*
 * 《C语言程序设计(强)》课程研讨报告 —— 选题：统计单词数量
 *
 * 程序采用两级菜单：
 *   第一步：选择数据来源（手动输入一行 / 读取文本文件）；
 *   第二步：数据处理（增加、删除、修改、查询、统计）。
 *
 * 统计功能保留大小写字母统计、大小写互换、英文单词计数、词频与逐行明细；
 * 编辑功能支持在指定字符位置插入内容、按第 N 个或全部删除/替换匹配内容、
 * 删除所有非单词内容并用指定连接符连接单词，以及查询全部匹配位置。
 * 每次修改后都可以把结果写入文件。
 *
 * 只依赖 ISO C11 标准库（stdio.h / stdlib.h / string.h）。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_WORD_LEN   64      /* 词频表中单个单词的最大保存长度（含 '\0'） */
#define LINE_PRINT_MAX 20      /* 逐行明细最多显示的行数 */
#define TOP_WORDS      10      /* 默认输出的高频词个数 */
#define PREVIEW_LEN    48      /* 逐行明细中原始内容预览的最大字节数 */

/* 一个单词及其出现次数（词频表的一项） */
typedef struct {
    char word[MAX_WORD_LEN];   /* 统一转换为小写后的单词 */
    int  count;                /* 出现次数 */
} WordFreq;

/* 一行文本的分析结果 */
typedef struct {
    int   line_no;             /* 行号，从 1 开始 */
    long  char_count;          /* 字符数（按字节计，不含行尾换行符） */
    int   upper_cnt;           /* 大写字母个数 */
    int   lower_cnt;           /* 小写字母个数 */
    int   word_cnt;            /* 英文单词个数 */
    char *raw;                 /* 原始行内容（动态分配） */
    char *converted;           /* 大小写转换后的行内容（动态分配） */
} LineStat;

/* 一次完整分析（单行或整个文件）的汇总结果 */
typedef struct {
    LineStat *lines;
    int       line_count;
    int       line_cap;

    WordFreq *freqs;
    int       freq_count;
    int       freq_cap;

    long long total_chars;
    long long total_upper;
    long long total_lower;
    long long total_words;
} TextStats;

/* 当前正在编辑的整篇文本（含换行符，'\0' 结尾） */
typedef struct {
    char  *text;
    size_t length;             /* 字节长度 */
    size_t capacity;
    char  *source;             /* 文件路径；手动输入时为 NULL */
} Document;

/* 字符判断 */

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

/* 统计结构体的初始化、扩容与释放 */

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
    free(st->freqs);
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

/* 核心算法 ：大小写字母统计与大小写互换 */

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

/* 核心算法 2：双状态标志法提取单词并累计词频 */

static int word_freq_add(TextStats *st, const char *word)
{
    int i;
    size_t len;

    for (i = 0; i < st->freq_count; i++) {
        if (strcmp(st->freqs[i].word, word) == 0) {
            st->freqs[i].count++;
            return 0;
        }
    }

    if (st->freq_count == st->freq_cap) {
        int new_cap = st->freq_cap > 0 ? st->freq_cap * 2 : 32;
        WordFreq *tmp = (WordFreq *)realloc(st->freqs,
                                            (size_t)new_cap * sizeof(WordFreq));
        if (tmp == NULL) {
            return -1;
        }
        st->freqs = tmp;
        st->freq_cap = new_cap;
    }

    len = strlen(word);
    if (len >= MAX_WORD_LEN) {
        len = MAX_WORD_LEN - 1;
    }
    memcpy(st->freqs[st->freq_count].word, word, len);
    st->freqs[st->freq_count].word[len] = '\0';
    st->freqs[st->freq_count].count = 1;
    st->freq_count++;
    return 0;
}

static int collect_words(TextStats *st, const char *src)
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
            if (word_freq_add(st, token) < 0) {
                return -1;
            }
            word_cnt++;
            in_word = 0;
        }
    }

    if (in_word) {
        token[tlen] = '\0';
        if (word_freq_add(st, token) < 0) {
            return -1;
        }
        word_cnt++;
    }
    return word_cnt;
}

static int text_stats_add_line(TextStats *st, const char *raw)
{
    LineStat *ln;
    size_t len = strlen(raw);
    int words;

    if (ensure_line_capacity(st) != 0) {
        return -1;
    }

    ln = &st->lines[st->line_count];
    ln->raw = (char *)malloc(len + 1);
    ln->converted = (char *)malloc(len + 1);
    if (ln->raw == NULL || ln->converted == NULL) {
        free(ln->raw);
        free(ln->converted);
        ln->raw = NULL;
        ln->converted = NULL;
        return -1;
    }
    st->line_count++;
    memcpy(ln->raw, raw, len + 1);

    ln->line_no = st->line_count;
    ln->char_count = (long)len;
    count_and_convert(raw, ln->converted, &ln->upper_cnt, &ln->lower_cnt);

    words = collect_words(st, raw);
    if (words < 0) {
        return -1;
    }
    ln->word_cnt = words;

    st->total_chars += ln->char_count;
    st->total_upper += ln->upper_cnt;
    st->total_lower += ln->lower_cnt;
    st->total_words += ln->word_cnt;
    return 0;
}

/* 通用输入：读取一行任意内容（调用者 free） */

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

    if (prompt != NULL) {
        printf("%s", prompt);
    }
    fflush(stdout);
    if (read_line(stdin, &line) <= 0) {
        free(line);
        return NULL;
    }
    return line;
}

/* 整篇文本的载入、修改与保存 */

static char *dup_string(const char *s)
{
    size_t len = strlen(s);
    char *p = (char *)malloc(len + 1);
    if (p != NULL) {
        memcpy(p, s, len + 1);
    }
    return p;
}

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

/* 读取整个文件；成功返回 0 */
static int doc_load_file(Document *doc, const char *path)
{
    FILE *fp = fopen(path, "rb");
    size_t cap = 4096;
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
    doc->source = dup_string(path);
    return 0;
}

static int doc_save(const Document *doc, const char *path)
{
    FILE *fp = fopen(path, "wb");

    if (fp == NULL) {
        fprintf(stderr, "错误：无法创建文件“%s”。\n", path);
        return -1;
    }
    if (doc->length > 0 && fwrite(doc->text, 1, doc->length, fp) != doc->length) {
        fclose(fp);
        fprintf(stderr, "错误：写入文件“%s”失败。\n", path);
        return -1;
    }
    if (fclose(fp) != 0) {
        fprintf(stderr, "错误：关闭文件“%s”失败。\n", path);
        return -1;
    }
    return 0;
}

/* 在字节位置 pos 处插入字符串 */
static int doc_insert(Document *doc, size_t pos, const char *text)
{
    size_t n = strlen(text);

    if (pos > doc->length) {
        return -1;
    }
    if (doc_reserve(doc, doc->length + n + 1) != 0) {
        return -1;
    }
    memmove(doc->text + pos + n, doc->text + pos, doc->length - pos + 1);
    memcpy(doc->text + pos, text, n);
    doc->length += n;
    return 0;
}

/* 删除字节区间 [pos, pos+n) */
static void doc_erase(Document *doc, size_t pos, size_t n)
{
    if (pos > doc->length || n > doc->length - pos) {
        return;
    }
    memmove(doc->text + pos, doc->text + pos + n,
            doc->length - pos - n + 1);
    doc->length -= n;
}

/* 查找 needle 的全部匹配，返回位置数组（调用者 free） */
static size_t *doc_find_all(const Document *doc, const char *needle,
                            size_t *out_count)
{
    size_t nlen = strlen(needle);
    size_t cap = 8;
    size_t cnt = 0;
    size_t i = 0;
    size_t *pos;

    *out_count = 0;
    if (nlen == 0 || doc->length < nlen) {
        return NULL;
    }
    pos = (size_t *)malloc(cap * sizeof(size_t));
    if (pos == NULL) {
        return NULL;
    }

    while (i + nlen <= doc->length) {
        if (memcmp(doc->text + i, needle, nlen) == 0) {
            if (cnt == cap) {
                size_t *tmp = (size_t *)realloc(pos,
                                                cap * 2 * sizeof(size_t));
                if (tmp == NULL) {
                    free(pos);
                    return NULL;
                }
                pos = tmp;
                cap *= 2;
            }
            pos[cnt++] = i;
            i += nlen;
        } else {
            i++;
        }
    }
    *out_count = cnt;
    return pos;
}

/* 把字节位置 pos 处的 old_len 字节替换成 repl */
static int doc_replace_at(Document *doc, size_t pos, size_t old_len,
                          const char *repl)
{
    doc_erase(doc, pos, old_len);
    return doc_insert(doc, pos, repl);
}

/* 替换全部匹配；返回替换次数，失败返回 -1 */
static int doc_replace_all(Document *doc, const char *needle, const char *repl)
{
    size_t nlen = strlen(needle);
    size_t rlen = strlen(repl);
    size_t count = 0;
    size_t *pos = doc_find_all(doc, needle, &count);
    long long delta;
    long long new_len;
    char *buf;
    size_t i;
    size_t last = 0;
    size_t out = 0;

    if (pos == NULL || count == 0) {
        free(pos);
        return 0;
    }

    delta = (long long)count * ((long long)rlen - (long long)nlen);
    new_len = (long long)doc->length + delta;
    if (new_len < 0) {
        free(pos);
        return -1;
    }
    buf = (char *)malloc((size_t)new_len + 1);
    if (buf == NULL) {
        free(pos);
        return -1;
    }

    for (i = 0; i < count; i++) {
        size_t p = pos[i];
        memcpy(buf + out, doc->text + last, p - last);
        out += p - last;
        memcpy(buf + out, repl, rlen);
        out += rlen;
        last = p + nlen;
    }
    memcpy(buf + out, doc->text + last, doc->length - last);
    out += doc->length - last;
    buf[out] = '\0';

    free(doc->text);
    doc->text = buf;
    doc->length = out;
    doc->capacity = out + 1;
    free(pos);
    return (int)count;
}

/* 删除所有非英文字母的字节，并用 sep 连接各单词 */
static int doc_join_words(Document *doc, const char *sep)
{
    size_t seplen = strlen(sep);
    size_t cap = doc->length + 16;
    size_t len = 0;
    size_t i = 0;
    int    first = 1;
    int    words = 0;
    char  *buf = (char *)malloc(cap + seplen);

    if (buf == NULL) {
        return -1;
    }

    while (i < doc->length) {
        if (is_english_letter((unsigned char)doc->text[i])) {
            size_t start = i;
            size_t wlen;
            size_t need;

            while (i < doc->length &&
                   is_english_letter((unsigned char)doc->text[i])) {
                i++;
            }
            wlen = i - start;
            need = len + (first ? 0 : seplen) + wlen + 1;
            if (need > cap) {
                size_t new_cap = cap;
                char *tmp;
                while (new_cap < need) {
                    new_cap *= 2;
                }
                tmp = (char *)realloc(buf, new_cap);
                if (tmp == NULL) {
                    free(buf);
                    return -1;
                }
                buf = tmp;
                cap = new_cap;
            }
            if (!first) {
                memcpy(buf + len, sep, seplen);
                len += seplen;
            }
            memcpy(buf + len, doc->text + start, wlen);
            len += wlen;
            first = 0;
            words++;
        } else {
            i++;
        }
    }

    buf[len] = '\0';
    free(doc->text);
    doc->text = buf;
    doc->length = len;
    doc->capacity = cap;
    return words;
}

/* UTF-8 字符数（把每个首字节算作一个字符） */
static size_t utf8_length(const char *s, size_t n)
{
    size_t i = 0;
    size_t count = 0;

    while (i < n) {
        i++;
        while (i < n && ((unsigned char)s[i] & 0xC0) == 0x80) {
            i++;
        }
        count++;
    }
    return count;
}

/* 第 chars 个字符之前的字节偏移（chars 从 0 开始） */
static size_t utf8_offset(const char *s, size_t n, size_t chars)
{
    size_t i = 0;
    size_t count = 0;

    while (i < n && count < chars) {
        i++;
        while (i < n && ((unsigned char)s[i] & 0xC0) == 0x80) {
            i++;
        }
        count++;
    }
    return i;
}

/* 把字节位置转换为行号、列号（字符列，从 1 开始） */
static void doc_locate(const Document *doc, size_t pos, int *line, int *col)
{
    size_t i = 0;

    *line = 1;
    *col = 1;
    while (i < pos && i < doc->length) {
        if (doc->text[i] == '\n') {
            (*line)++;
            *col = 1;
            i++;
        } else {
            i++;
            while (i < pos && i < doc->length &&
                   ((unsigned char)doc->text[i] & 0xC0) == 0x80) {
                i++;
            }
            (*col)++;
        }
    }
}

/* 从 Document 构建统计结果                                            */

static int add_line_range(TextStats *st, const char *text, size_t len)
{
    char *line = (char *)malloc(len + 1);
    int rc;

    if (line == NULL) {
        return -1;
    }
    memcpy(line, text, len);
    line[len] = '\0';
    while (len > 0 && line[len - 1] == '\r') {
        line[--len] = '\0';
    }
    rc = text_stats_add_line(st, line);
    free(line);
    return rc;
}

static int build_stats(const Document *doc, TextStats *st)
{
    size_t i;
    size_t start = 0;

    text_stats_init(st);
    for (i = 0; i < doc->length; i++) {
        if (doc->text[i] == '\n') {
            if (add_line_range(st, doc->text + start, i - start) != 0) {
                text_stats_free(st);
                return -1;
            }
            start = i + 1;
        }
    }
    if (start < doc->length) {
        if (add_line_range(st, doc->text + start,
                           doc->length - start) != 0) {
            text_stats_free(st);
            return -1;
        }
    }
    return 0;
}

/* 统计结果的输出 */

static void print_line_result(const LineStat *ln)
{
    printf("\n-------------------- 第 %d 行 --------------------\n", ln->line_no);
    printf("原始字符串　：%s\n", ln->raw);
    printf("大写字母个数：%d\n", ln->upper_cnt);
    printf("小写字母个数：%d\n", ln->lower_cnt);
    printf("大小写转换后：%s\n", ln->converted);
    printf("英文单词数量：%d\n", ln->word_cnt);
}

static int cmp_word_freq(const void *a, const void *b)
{
    const WordFreq *x = (const WordFreq *)a;
    const WordFreq *y = (const WordFreq *)b;

    if (x->count != y->count) {
        return y->count - x->count;
    }
    return strcmp(x->word, y->word);
}

static void print_word_freq(TextStats *st, int top_n)
{
    int i;
    int n = st->freq_count;

    if (n == 0) {
        printf("\n（文本中没有英文单词，词频表为空。）\n");
        return;
    }
    if (top_n <= 0) {
        printf("\n（未指定要显示的高频词个数，跳过词频表。）\n");
        return;
    }
    if (top_n > n) {
        top_n = n;
    }

    qsort(st->freqs, (size_t)n, sizeof(WordFreq), cmp_word_freq);

    printf("\n----------------- 高频单词 Top %d -----------------\n", top_n);
    printf("  序号  单词                       出现次数\n");
    printf("  ----  ------------------------  --------\n");
    for (i = 0; i < top_n; i++) {
        printf("  %4d  %-24s  %8d\n",
               i + 1, st->freqs[i].word, st->freqs[i].count);
    }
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

static void print_file_summary(const TextStats *st, const char *label)
{
    printf("\n================ 文本统计汇总 ================\n");
    printf("  数据来源　　　：%s\n", label);
    printf("  总行数　　　　：%d\n", st->line_count);
    printf("  总字符数(字节)：%lld\n", st->total_chars);
    printf("  大写字母总数　：%lld\n", st->total_upper);
    printf("  小写字母总数　：%lld\n", st->total_lower);
    printf("  英文单词总数　：%lld\n", st->total_words);
    printf("  不同单词个数　：%d\n", st->freq_count);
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

/* 修改后的保存 */

static void save_after_edit(Document *doc)
{
    char *answer = prompt_line("\n是否把修改后的内容写入文件？(y/n): ");
    char *path;
    const char *target;

    if (answer == NULL) {
        return;
    }
    if (answer[0] != 'y' && answer[0] != 'Y') {
        free(answer);
        return;
    }
    free(answer);

    if (doc->source != NULL) {
        printf("请输入输出文件路径（直接回车覆盖源文件：%s）：\n", doc->source);
    } else {
        printf("请输入输出文件路径（直接回车保存为 result.txt）：\n");
    }
    path = prompt_line("> ");
    if (path == NULL) {
        return;
    }
    if (path[0] != '\0') {
        target = path;
    } else {
        target = doc->source != NULL ? doc->source : "result.txt";
    }
    if (doc_save(doc, target) == 0) {
        printf("已写入文件：%s\n", target);
    }
    free(path);
}

/* 第二步菜单：数据处理 */

/* 选择“第几个”：返回 1 表示成功，*index 为 0 表示全部 */
static int ask_occurrence(size_t count, size_t *index)
{
    char *s = prompt_line("请选择第几个（0 表示全部）：\n> ");
    char *end = NULL;
    unsigned long v;

    if (s == NULL) {
        return 0;
    }
    v = strtoul(s, &end, 10);
    if (end == s || *end != '\0' || v > count) {
        printf("选择无效。\n");
        free(s);
        return 0;
    }
    free(s);
    *index = (size_t)v;
    return 1;
}

static void menu_insert(Document *doc)
{
    char *content;
    char *pos_text;
    char *end = NULL;
    unsigned long pos;
    size_t chars;
    size_t byte;

    printf("\n===== 1. 增加数据 =====\n");
    content = prompt_line("请输入要插入的内容：\n> ");
    if (content == NULL) {
        return;
    }
    chars = utf8_length(doc->text, doc->length);
    printf("请输入插入位置（1~%zu，按字符计；1 表示插到最前面）：\n", chars + 1);
    pos_text = prompt_line("> ");
    if (pos_text == NULL) {
        free(content);
        return;
    }
    pos = strtoul(pos_text, &end, 10);
    if (end == pos_text || *end != '\0' || pos < 1 || pos > chars + 1) {
        printf("位置无效。\n");
        free(pos_text);
        free(content);
        return;
    }
    free(pos_text);

    byte = utf8_offset(doc->text, doc->length, (size_t)pos - 1);
    if (doc_insert(doc, byte, content) != 0) {
        fprintf(stderr, "错误：内存不足，插入失败。\n");
    } else {
        printf("已在字符位置 %lu 插入内容，当前共 %zu 个字符。\n",
               pos, utf8_length(doc->text, doc->length));
        save_after_edit(doc);
    }
    free(content);
}

static void delete_target(Document *doc)
{
    char *needle;
    size_t count = 0;
    size_t *pos;
    size_t nlen;
    size_t k;
    size_t i;

    needle = prompt_line("请输入要删除的内容：\n> ");
    if (needle == NULL) {
        return;
    }
    if (needle[0] == '\0') {
        printf("要删除的内容不能为空。\n");
        free(needle);
        return;
    }
    nlen = strlen(needle);
    pos = doc_find_all(doc, needle, &count);
    if (count == 0) {
        printf("未找到匹配内容。\n");
        free(pos);
        free(needle);
        return;
    }

    printf("共找到 %zu 处匹配：\n", count);
    for (i = 0; i < count; i++) {
        int line, col;
        doc_locate(doc, pos[i], &line, &col);
        printf("  第%zu处：字符位置 %zu（第 %d 行第 %d 列）\n",
               i + 1, utf8_length(doc->text, pos[i]) + 1, line, col);
    }
    if (!ask_occurrence(count, &k)) {
        free(pos);
        free(needle);
        return;
    }

    if (k == 0) {
        for (i = count; i > 0; i--) {
            doc_erase(doc, pos[i - 1], nlen);
        }
        printf("已删除全部 %zu 处匹配内容。\n", count);
    } else {
        doc_erase(doc, pos[k - 1], nlen);
        printf("已删除第 %zu 处匹配内容。\n", k);
    }
    save_after_edit(doc);
    free(pos);
    free(needle);
}

static void delete_non_words(Document *doc)
{
    char *sep;
    int words;

    sep = prompt_line("请输入连接单词用的内容（可以为空）：\n> ");
    if (sep == NULL) {
        return;
    }
    words = doc_join_words(doc, sep);
    if (words < 0) {
        fprintf(stderr, "错误：内存不足，操作失败。\n");
    } else {
        printf("已删除所有非单词内容，保留 %d 个单词。\n", words);
        save_after_edit(doc);
    }
    free(sep);
}

static void menu_delete(Document *doc)
{
    for (;;) {
        char *choice;

        printf("\n===== 2. 删除数据 =====\n");
        printf("  1. 删除指定内容（第 N 个或全部）\n");
        printf("  2. 删除所有非单词内容，并用指定内容连接单词\n");
        printf("  0. 返回\n");
        choice = prompt_line("请选择：");
        if (choice == NULL) {
            return;
        }
        if (choice[0] == '0') {
            free(choice);
            return;
        } else if (choice[0] == '1') {
            free(choice);
            delete_target(doc);
        } else if (choice[0] == '2') {
            free(choice);
            delete_non_words(doc);
        } else {
            printf("无效的选择。\n");
            free(choice);
        }
    }
}

static void menu_modify(Document *doc)
{
    char *old_text;
    char *new_text;
    size_t count = 0;
    size_t *pos;
    size_t k;
    size_t i;

    printf("\n===== 3. 修改数据 =====\n");
    old_text = prompt_line("请输入要查找的内容：\n> ");
    if (old_text == NULL) {
        return;
    }
    if (old_text[0] == '\0') {
        printf("查找内容不能为空。\n");
        free(old_text);
        return;
    }
    new_text = prompt_line("请输入替换成的内容（可以为空）：\n> ");
    if (new_text == NULL) {
        free(old_text);
        return;
    }

    pos = doc_find_all(doc, old_text, &count);
    if (count == 0) {
        printf("未找到匹配内容。\n");
        free(pos);
        free(new_text);
        free(old_text);
        return;
    }
    printf("共找到 %zu 处匹配：\n", count);
    for (i = 0; i < count; i++) {
        int line, col;
        doc_locate(doc, pos[i], &line, &col);
        printf("  第%zu处：字符位置 %zu（第 %d 行第 %d 列）\n",
               i + 1, utf8_length(doc->text, pos[i]) + 1, line, col);
    }
    if (!ask_occurrence(count, &k)) {
        free(pos);
        free(new_text);
        free(old_text);
        return;
    }

    if (k == 0) {
        int replaced = doc_replace_all(doc, old_text, new_text);
        if (replaced < 0) {
            fprintf(stderr, "错误：内存不足，替换失败。\n");
        } else {
            printf("已替换全部 %d 处匹配内容。\n", replaced);
        }
    } else {
        if (doc_replace_at(doc, pos[k - 1], strlen(old_text), new_text) != 0) {
            fprintf(stderr, "错误：内存不足，替换失败。\n");
        } else {
            printf("已替换第 %zu 处匹配内容。\n", k);
        }
    }
    save_after_edit(doc);
    free(pos);
    free(new_text);
    free(old_text);
}

static void menu_search(Document *doc)
{
    char *needle;
    size_t count = 0;
    size_t *pos;
    size_t i;

    printf("\n===== 4. 查询数据 =====\n");
    needle = prompt_line("请输入要查询的内容：\n> ");
    if (needle == NULL) {
        return;
    }
    if (needle[0] == '\0') {
        printf("查询内容不能为空。\n");
        free(needle);
        return;
    }

    pos = doc_find_all(doc, needle, &count);
    if (count == 0) {
        printf("未找到匹配内容。\n");
    } else {
        printf("共找到 %zu 处匹配：\n", count);
        for (i = 0; i < count; i++) {
            int line, col;
            doc_locate(doc, pos[i], &line, &col);
            printf("  第%zu处：字符位置 %zu，第 %d 行第 %d 列，字节偏移 %zu\n",
                   i + 1, utf8_length(doc->text, pos[i]) + 1,
                   line, col, pos[i]);
        }
    }
    free(pos);
    free(needle);
}

/* 统计子菜单：保留原先的全部统计功能 */
static void menu_statistics(Document *doc)
{
    for (;;) {
        char *choice;

        printf("\n===== 5. 统计功能 =====\n");
        printf("  1. 大小写字母统计与大小写互换（逐行）\n");
        printf("  2. 英文单词数量\n");
        printf("  3. 高频单词 Top %d\n", TOP_WORDS);
        printf("  4. 全文汇总与逐行明细\n");
        printf("  5. 另存大小写转换后的全文\n");
        printf("  0. 返回\n");
        choice = prompt_line("请选择：");
        if (choice == NULL) {
            return;
        }
        if (choice[0] == '0') {
            free(choice);
            return;
        }

        if (choice[0] >= '1' && choice[0] <= '5') {
            TextStats st;
            const char *label = doc->source != NULL ? doc->source : "手动输入";
            int ok = build_stats(doc, &st) == 0;

            if (!ok) {
                fprintf(stderr, "错误：内存不足，统计失败。\n");
                free(choice);
                continue;
            }
            if (choice[0] == '1') {
                int i;
                int n = st.line_count < LINE_PRINT_MAX ?
                        st.line_count : LINE_PRINT_MAX;
                printf("\n大写字母总数：%lld　小写字母总数：%lld\n",
                       st.total_upper, st.total_lower);
                for (i = 0; i < n; i++) {
                    print_line_result(&st.lines[i]);
                }
                if (st.line_count > n) {
                    printf("\n……（其余 %d 行略）\n", st.line_count - n);
                }
            } else if (choice[0] == '2') {
                printf("\n英文单词总数：%lld\n", st.total_words);
            } else if (choice[0] == '3') {
                print_word_freq(&st, TOP_WORDS);
            } else if (choice[0] == '4') {
                print_file_summary(&st, label);
                print_line_table(&st);
            } else {
                char *path = prompt_line(
                    "\n请输入保存路径（直接回车保存为 converted.txt）：\n> ");
                const char *target;
                if (path == NULL) {
                    text_stats_free(&st);
                    free(choice);
                    continue;
                }
                target = path[0] != '\0' ? path : "converted.txt";
                if (save_converted(&st, target) == 0) {
                    printf("大小写转换后的全文已保存到：%s\n", target);
                }
                free(path);
            }
            text_stats_free(&st);
        } else {
            printf("无效的选择。\n");
        }
        free(choice);
    }
}

static void menu_data(Document *doc)
{
    for (;;) {
        char *choice;

        printf("\n============ 第二步：数据处理 ============\n");
        printf("  当前数据来源：%s\n",
               doc->source != NULL ? doc->source : "手动输入");
        printf("  当前内容长度：%zu 个字符 / %zu 字节\n",
               utf8_length(doc->text, doc->length), doc->length);
        printf("  1. 增加数据（在指定字符位置插入）\n");
        printf("  2. 删除数据\n");
        printf("  3. 修改数据\n");
        printf("  4. 查询数据\n");
        printf("  5. 统计功能（大小写 / 单词 / 词频 / 明细）\n");
        printf("  0. 退出（返回数据来源选择）\n");
        choice = prompt_line("请选择：");
        if (choice == NULL) {
            return;
        }
        switch (choice[0]) {
        case '0':
            free(choice);
            return;
        case '1':
            free(choice);
            menu_insert(doc);
            break;
        case '2':
            free(choice);
            menu_delete(doc);
            break;
        case '3':
            free(choice);
            menu_modify(doc);
            break;
        case '4':
            free(choice);
            menu_search(doc);
            break;
        case '5':
            free(choice);
            menu_statistics(doc);
            break;
        default:
            printf("无效的选择。\n");
            free(choice);
            break;
        }
    }
}

/* 第一步菜单：选择数据来源 */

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

/* 程序入口 */
int main(void)
{
    Document doc;

    doc_init(&doc);
    if (doc.text == NULL) {
        fprintf(stderr, "错误：内存不足，程序无法启动。\n");
        return 1;
    }

    printf("==================================================\n");
    printf("          单词统计与文本处理程序\n");
    printf("==================================================\n");

    while (menu_source(&doc)) {
        menu_data(&doc);
    }

    doc_free(&doc);
    printf("\n感谢使用，程序已结束。\n");
    return 0;
}
