/*
 * 《C语言程序设计(强)》课程研讨报告 —— 选题：统计单词数量
 * 单链表版：单词统计与单词表管理
 *
 * WordNode   : 单词及其出现次数的链表结点
 * WordList   : 单链表（head / tail / size）
 * 菜单：选择数据来源 → 单词表管理（增删改查、排序、统计）与文本统计。
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "word_stats.h"

/* 输入辅助 */

int read_line(FILE *fp, char **out)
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

char *prompt_line(const char *prompt)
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

void copy_text(char *dst, size_t size, const char *src)
{
    if (size == 0) {
        return;
    }
    snprintf(dst, size, "%s", src);
}

int parse_int(const char *s, int *value)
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

/* 字符判断与大小写转换 */

int is_upper_letter(unsigned char ch)
{
    return ch >= 'A' && ch <= 'Z';
}

int is_lower_letter(unsigned char ch)
{
    return ch >= 'a' && ch <= 'z';
}

int is_english_letter(unsigned char ch)
{
    return is_upper_letter(ch) || is_lower_letter(ch);
}

char to_lower_letter(unsigned char ch)
{
    if (is_upper_letter(ch)) {
        return (char)(ch + ('a' - 'A'));
    }
    return (char)ch;
}

void count_and_convert(const char *src, char *dst,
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
int normalize_word(const char *src, char *dst, size_t size)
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

/* 单词表：单链表的初始化、查找、插入、删除、排序和统计 */

void wl_init(WordList *list)
{
    if (list == NULL) {
        return;
    }
    list->head = NULL;
    list->tail = NULL;
    list->size = 0;
}

void wl_free(WordList *list)
{
    WordNode *cur;

    if (list == NULL) {
        return;
    }
    cur = list->head;
    while (cur != NULL) {
        WordNode *next = cur->next;
        free(cur);
        cur = next;
    }
    list->head = NULL;
    list->tail = NULL;
    list->size = 0;
}

WordNode *wl_node_at(const WordList *list, int index)
{
    WordNode *cur;
    int i = 0;

    if (list == NULL || index < 0 || index >= list->size) {
        return NULL;
    }
    cur = list->head;
    while (cur != NULL && i < index) {
        cur = cur->next;
        i++;
    }
    return cur;
}

int wl_find(const WordList *list, const char *word)
{
    const WordNode *cur;
    int index = 0;

    if (list == NULL || word == NULL) {
        return -1;
    }
    cur = list->head;
    while (cur != NULL) {
        if (strcmp(cur->word, word) == 0) {
            return index;
        }
        cur = cur->next;
        index++;
    }
    return -1;
}

/* 已存在则累加次数；不存在则分配新结点并追加到链表尾部 */
int wl_add_count(WordList *list, const char *word, int count)
{
    WordNode *cur;
    WordNode *node;

    if (list == NULL || word == NULL || word[0] == '\0' || count <= 0) {
        return 0;
    }
    cur = list->head;
    while (cur != NULL) {
        if (strcmp(cur->word, word) == 0) {
            cur->count += count;
            return 1;
        }
        cur = cur->next;
    }
    node = (WordNode *)malloc(sizeof(WordNode));
    if (node == NULL) {
        return 0;
    }
    copy_text(node->word, MAX_WORD_LEN, word);
    node->count = count;
    node->next = NULL;
    if (list->tail != NULL) {
        list->tail->next = node;
    } else {
        list->head = node;
    }
    list->tail = node;
    list->size++;
    return 1;
}

int wl_delete_at(WordList *list, int index)
{
    WordNode *prev = NULL;
    WordNode *cur;
    int i = 0;

    if (list == NULL || index < 0 || index >= list->size) {
        return 0;
    }
    cur = list->head;
    while (cur != NULL && i < index) {
        prev = cur;
        cur = cur->next;
        i++;
    }
    if (cur == NULL) {
        return 0;
    }
    if (prev != NULL) {
        prev->next = cur->next;
    } else {
        list->head = cur->next;
    }
    if (list->tail == cur) {
        list->tail = prev;
    }
    free(cur);
    list->size--;
    return 1;
}

/* 单趟双指针按单词删除，避免先查找再按索引删除的二次遍历，并同步维护 head/tail */
int wl_delete_word(WordList *list, const char *word)
{
    WordNode *prev = NULL;
    WordNode *cur;

    if (list == NULL || word == NULL) {
        return 0;
    }
    cur = list->head;
    while (cur != NULL) {
        if (strcmp(cur->word, word) == 0) {
            if (prev != NULL) {
                prev->next = cur->next;
            } else {
                list->head = cur->next;
            }
            if (list->tail == cur) {
                list->tail = prev;
            }
            free(cur);
            list->size--;
            return 1;
        }
        prev = cur;
        cur = cur->next;
    }
    return 0;
}

long long wl_total(const WordList *list)
{
    const WordNode *cur;
    long long total = 0;

    if (list == NULL) {
        return 0;
    }
    cur = list->head;
    while (cur != NULL) {
        total += cur->count;
        cur = cur->next;
    }
    return total;
}

/* 单链表归并排序：只修改 next 指针，不复制结点数据 */
static WordNode *merge_word_nodes(WordNode *a, WordNode *b, int by_count)
{
    WordNode dummy;
    WordNode *tail = &dummy;

    dummy.next = NULL;
    while (a != NULL && b != NULL) {
        int take_a;
        if (by_count) {
            if (a->count != b->count) {
                take_a = a->count > b->count;
            } else {
                take_a = strcmp(a->word, b->word) <= 0;
            }
        } else {
            take_a = strcmp(a->word, b->word) <= 0;
        }
        if (take_a) {
            tail->next = a;
            a = a->next;
        } else {
            tail->next = b;
            b = b->next;
        }
        tail = tail->next;
    }
    tail->next = (a != NULL) ? a : b;
    return dummy.next;
}

static WordNode *sort_word_nodes(WordNode *head, int by_count)
{
    WordNode *slow;
    WordNode *fast;
    WordNode *right;

    if (head == NULL || head->next == NULL) {
        return head;
    }
    slow = head;
    fast = head->next;
    while (fast != NULL && fast->next != NULL) {
        slow = slow->next;
        fast = fast->next->next;
    }
    right = slow->next;
    slow->next = NULL;
    return merge_word_nodes(sort_word_nodes(head, by_count),
                            sort_word_nodes(right, by_count), by_count);
}

static void wl_finish_sort(WordList *list)
{
    WordNode *cur;

    list->tail = NULL;
    if (list->head == NULL) {
        return;
    }
    cur = list->head;
    while (cur->next != NULL) {
        cur = cur->next;
    }
    list->tail = cur;
}

void wl_sort_by_word(WordList *list)
{
    if (list == NULL || list->size <= 1) {
        return;
    }
    list->head = sort_word_nodes(list->head, 0);
    wl_finish_sort(list);
}

void wl_sort_by_count(WordList *list)
{
    if (list == NULL || list->size <= 1) {
        return;
    }
    list->head = sort_word_nodes(list->head, 1);
    wl_finish_sort(list);
}

void wl_display(const WordList *list)
{
    const WordNode *cur = list->head;
    int i = 0;

    if (list->size == 0) {
        printf("单词表为空。\n");
        return;
    }
    printf("\n当前共有 %d 个不同单词：\n", list->size);
    printf(" 序号  单词                       出现次数\n");
    printf(" ----  ------------------------  --------\n");
    while (cur != NULL) {
        printf(" %4d  %-24s  %8d\n", i + 1, cur->word, cur->count);
        cur = cur->next;
        i++;
    }
}

/* 深拷贝临时链表后按频次排序绘制 Top-N 横向直方图，不破坏原链表顺序 */
void wl_print_histogram(const WordList *list)
{
    WordList copy;
    const WordNode *cur;
    int max_cnt;
    int shown = 0;

    if (list == NULL || list->size == 0) {
        printf("单词表为空，无法绘制词频直方图。\n");
        return;
    }
    wl_init(&copy);
    for (cur = list->head; cur != NULL; cur = cur->next) {
        if (!wl_add_count(&copy, cur->word, cur->count)) {
            wl_free(&copy);
            printf("错误：内存不足，无法生成直方图。\n");
            return;
        }
    }
    wl_sort_by_count(&copy);
    max_cnt = copy.head != NULL ? copy.head->count : 1;
    if (max_cnt <= 0) {
        max_cnt = 1;
    }

    printf("\n=========== 词频 Top-%d 横向直方图 ===========\n",
           copy.size < HIST_TOP_N ? copy.size : HIST_TOP_N);
    for (cur = copy.head; cur != NULL && shown < HIST_TOP_N; cur = cur->next) {
        int bar = (int)((long long)cur->count * HIST_BAR_MAX / max_cnt);
        int j;
        if (bar < 1) {
            bar = 1;
        }
        printf("  %-14s | ", cur->word);
        for (j = 0; j < bar; j++) {
            putchar('#');
        }
        printf(" (%d)\n", cur->count);
        shown++;
    }
    wl_free(&copy);
}

void print_table_stats(const WordList *list)
{
    const WordNode *cur = list->head;
    const WordNode *max_node = NULL;
    int once = 0;
    long long total;
    double avg;

    if (list->size == 0) {
        printf("单词表为空，无法统计。\n");
        return;
    }
    total = wl_total(list);
    avg = (double)total / list->size;
    while (cur != NULL) {
        if (max_node == NULL || cur->count > max_node->count) {
            max_node = cur;
        }
        if (cur->count == 1) {
            once++;
        }
        cur = cur->next;
    }

    printf("\n================ 单词表统计 ================\n");
    printf("  不同单词数  ：%d\n", list->size);
    printf("  单词总次数  ：%lld\n", total);
    printf("  平均次数    ：%.2f\n", avg);
    printf("  最高频单词  ：%s（%d 次）\n", max_node->word, max_node->count);
    printf("  只出现 1 次的单词数：%d\n", once);
    wl_print_histogram(list);
}

/* 单词表单链表文件持久化保存与重新导入（CSV 格式：word,count） */
int wl_save_file(const WordList *list, const char *path)
{
    FILE *fp;
    const WordNode *cur;

    if (list == NULL || path == NULL || path[0] == '\0') {
        return -1;
    }
    fp = fopen(path, "wb");
    if (fp == NULL) {
        fprintf(stderr, "错误：无法创建单词表文件“%s”。\n", path);
        return -1;
    }
    fprintf(fp, "# word_stats_table_v1\n");
    for (cur = list->head; cur != NULL; cur = cur->next) {
        fprintf(fp, "%s,%d\n", cur->word, cur->count);
    }
    if (fclose(fp) != 0) {
        fprintf(stderr, "错误：写入单词表文件“%s”失败。\n", path);
        return -1;
    }
    return 0;
}

int wl_load_file(WordList *list, const char *path, int *loaded_rows)
{
    FILE *fp;
    char *line = NULL;
    int rc;
    int first_line = 1;
    int ok_rows = 0;

    if (list == NULL || path == NULL || path[0] == '\0') {
        return -1;
    }
    fp = fopen(path, "rb");
    if (fp == NULL) {
        fprintf(stderr, "错误：无法打开单词表文件“%s”。\n", path);
        return -1;
    }
    wl_free(list);
    while ((rc = read_line(fp, &line)) > 0) {
        char *p = line;
        char *comma;
        char norm[MAX_WORD_LEN];
        int cnt;

        if (first_line) {
            first_line = 0;
            if ((unsigned char)p[0] == 0xEF &&
                (unsigned char)p[1] == 0xBB &&
                (unsigned char)p[2] == 0xBF) {
                p += 3;
            }
        }
        if (p[0] == '\0' || p[0] == '#') {
            free(line);
            continue;
        }
        comma = strchr(p, ',');
        if (comma == NULL) {
            free(line);
            continue;
        }
        *comma = '\0';
        if (normalize_word(p, norm, sizeof(norm)) &&
            parse_int(comma + 1, &cnt) && cnt >= 1 && cnt <= 1000000) {
            if (!wl_add_count(list, norm, cnt)) {
                free(line);
                fclose(fp);
                wl_free(list);
                fprintf(stderr, "错误：内存不足，加载单词表失败。\n");
                return -1;
            }
            ok_rows++;
        }
        free(line);
    }
    fclose(fp);
    if (rc < 0) {
        wl_free(list);
        fprintf(stderr, "错误：读取单词表文件“%s”失败。\n", path);
        return -1;
    }
    if (loaded_rows != NULL) {
        *loaded_rows = ok_rows;
    }
    return 0;
}

/* 文本统计结构 */

void text_stats_init(TextStats *st)
{
    memset(st, 0, sizeof(*st));
}

void text_stats_free(TextStats *st)
{
    int i;
    for (i = 0; i < st->line_count; i++) {
        free(st->lines[i].raw);
        free(st->lines[i].converted);
    }
    free(st->lines);
    text_stats_init(st);
}

int ensure_line_capacity(TextStats *st)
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
int collect_words(WordList *wa, const char *src)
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
            if (!wl_add_count(wa, token, 1)) {
                return -1;
            }
            word_cnt++;
            in_word = 0;
        }
    }
    if (in_word) {
        token[tlen] = '\0';
        if (!wl_add_count(wa, token, 1)) {
            return -1;
        }
        word_cnt++;
    }
    return word_cnt;
}

int add_line_range(TextStats *st, WordList *wa,
                          const char *text, size_t len)
{
    LineStat *ln;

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
    return 1;
}

/* 文本（Document）的载入 */

void doc_init(Document *doc)
{
    doc->text = (char *)malloc(1);
    doc->length = 0;
    doc->capacity = doc->text != NULL ? 1 : 0;
    doc->source = NULL;
    if (doc->text != NULL) {
        doc->text[0] = '\0';
    }
}

void doc_free(Document *doc)
{
    free(doc->text);
    free(doc->source);
    doc->text = NULL;
    doc->source = NULL;
    doc->length = 0;
    doc->capacity = 0;
}

int doc_reserve(Document *doc, size_t need)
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

int doc_set(Document *doc, const char *data, size_t len)
{
    if (doc_reserve(doc, len + 1) != 0) {
        return -1;
    }
    memcpy(doc->text, data, len);
    doc->text[len] = '\0';
    doc->length = len;
    return 0;
}

int doc_load_file(Document *doc, const char *path)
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

/* 把整篇文本拆成行，构建 TextStats 和 WordList */
int analyze_document(const Document *doc, TextStats *st, WordList *wa)
{
    size_t i;
    size_t start = 0;

    text_stats_init(st);
    wl_init(wa);
    for (i = 0; i < doc->length; i++) {
        if (doc->text[i] == '\n') {
            if (!add_line_range(st, wa, doc->text + start, i - start)) {
                text_stats_free(st);
                wl_free(wa);
                return 0;
            }
            start = i + 1;
        }
    }
    if (start < doc->length) {
        if (!add_line_range(st, wa, doc->text + start,
                            doc->length - start)) {
            text_stats_free(st);
            wl_free(wa);
            return 0;
        }
    }
    return 1;
}

/* 统计结果输出 */

void print_line_result(const LineStat *ln)
{
    printf("\n-------------------- 第 %d 行 --------------------\n", ln->line_no);
    printf("原始字符串　：%s\n", ln->raw);
    printf("大写字母个数：%d\n", ln->upper_cnt);
    printf("小写字母个数：%d\n", ln->lower_cnt);
    printf("大小写转换后：%s\n", ln->converted);
    printf("英文单词数量：%d\n", ln->word_cnt);
}

void print_preview(const char *text)
{
    size_t len = strlen(text);
    size_t cut = len;

    if (len > PREVIEW_LEN) {
        cut = PREVIEW_LEN;
        while (cut > 0 && ((unsigned char)text[cut] & 0xC0) == 0x80) {
            cut--;
        }
    }
    printf("%.*s", (int)cut, text);
    if (cut < len) {
        printf("...");
    }
}

void print_text_summary(const TextStats *st, const char *label)
{
    printf("\n================ 文本统计汇总 ================\n");
    printf("  数据来源　　　：%s\n", label);
    printf("  总行数　　　　：%d\n", st->line_count);
    printf("  总字符数(字节)：%lld\n", st->total_chars);
    printf("  大写字母总数　：%lld\n", st->total_upper);
    printf("  小写字母总数　：%lld\n", st->total_lower);
    printf("  英文单词总数　：%lld\n", st->total_words);
}

void print_line_table(const TextStats *st)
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

int save_converted(const TextStats *st, const char *path)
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

/* 单词表管理菜单 */

static int is_menu_choice(const char *s, char c)
{
    return s != NULL && s[0] == c && s[1] == '\0';
}

int read_count_value(const char *prompt, int *value)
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

void menu_add_word(WordList *a)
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
    if (wl_find(a, word) >= 0) {
        printf("单词“%s”已存在；如需修改次数请使用“修改单词”。\n", word);
        return;
    }
    if (!read_count_value("请输入出现次数（1~1000000）：\n> ", &count)) {
        return;
    }
    if (!wl_add_count(a, word, count)) {
        printf("内存不足，增加失败。\n");
        return;
    }
    printf("已增加单词“%s”，出现次数 %d。\n", word, count);
}

void menu_delete_word(WordList *a)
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
        if (is_menu_choice(choice, '0')) {
            free(choice);
            return;
        }
        if (is_menu_choice(choice, '1')) {
            char *line;
            char word[MAX_WORD_LEN];
            free(choice);
            line = prompt_line("请输入要删除的单词：\n> ");
            if (line == NULL) {
                return;
            }
            if (!normalize_word(line, word, sizeof(word))) {
                printf("单词只能由英文字母组成。\n");
            } else if (!wl_delete_word(a, word)) {
                printf("单词表中没有“%s”。\n", word);
            } else {
                printf("已删除单词“%s”。\n", word);
            }
            free(line);
        } else if (is_menu_choice(choice, '2')) {
            char *line;
            int pos;
            free(choice);
            line = prompt_line("请输入要删除的位置（从 1 开始）：\n> ");
            if (line == NULL) {
                return;
            }
            if (!parse_int(line, &pos) || pos < 1 || pos > a->size) {
                printf("位置无效。\n");
            } else if (wl_delete_at(a, pos - 1)) {
                printf("已删除第 %d 个单词。\n", pos);
            }
            free(line);
        } else {
            printf("无效的选择。\n");
            free(choice);
        }
    }
}

void menu_modify_word(WordList *a)
{
    char *line;
    char old_word[MAX_WORD_LEN];
    char new_word[MAX_WORD_LEN];
    int idx;
    int count;
    WordNode *node;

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
    idx = wl_find(a, old_word);
    if (idx < 0) {
        printf("单词表中没有“%s”。\n", old_word);
        return;
    }
    node = wl_node_at(a, idx);
    if (node == NULL) {
        return;
    }
    printf("当前记录：单词“%s”，出现次数 %d。\n",
           node->word, node->count);

    line = prompt_line("请输入新单词（直接回车保持不变）：\n> ");
    if (line == NULL) {
        return;
    }
    if (line[0] != '\0') {
        if (!normalize_word(line, new_word, sizeof(new_word))) {
            printf("新单词无效，单词拼写保持不变。\n");
        } else if (strcmp(new_word, old_word) != 0 &&
                   wl_find(a, new_word) >= 0) {
            printf("单词“%s”已存在，不能改为重复单词。\n", new_word);
        } else {
            copy_text(node->word, MAX_WORD_LEN, new_word);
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
            printf("次数无效，保持不变。\n");
        } else {
            node->count = count;
            printf("出现次数已改为 %d。\n", count);
        }
    }
    free(line);
}

void menu_query_word(const WordList *a)
{
    char *line;
    char word[MAX_WORD_LEN];
    int idx;
    const WordNode *node;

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
    idx = wl_find(a, word);
    if (idx < 0) {
        printf("单词表中没有“%s”。\n", word);
    } else {
        node = wl_node_at(a, idx);
        printf("找到第 %d 个单词：“%s”，出现次数 %d。\n",
               idx + 1, node->word, node->count);
    }
}

void menu_show_words(WordList *a)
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
        if (is_menu_choice(choice, '0')) {
            free(choice);
            return;
        }
        if (is_menu_choice(choice, '1')) {
            wl_sort_by_count(a);
            wl_display(a);
        } else if (is_menu_choice(choice, '2')) {
            wl_sort_by_word(a);
            wl_display(a);
        } else if (is_menu_choice(choice, '3')) {
            wl_display(a);
        } else {
            printf("无效的选择。\n");
        }
        free(choice);
    }
}

/* 文本统计子菜单 */
void menu_text_stats(const TextStats *st, const char *label)
{
    for (;;) {
        char *choice;

        printf("\n===== 7. 文本统计 =====\n");
        printf("  1. 大小写字母统计与大小写互换（逐行）\n");
        printf("  2. 英文单词数量\n");
        printf("  3. 全文汇总与逐行明细\n");
        printf("  4. 另存大小写转换后的全文\n");
        printf("  0. 返回\n");
        choice = prompt_line("请选择：");
        if (choice == NULL) {
            return;
        }
        if (is_menu_choice(choice, '0')) {
            free(choice);
            return;
        }
        if (is_menu_choice(choice, '1')) {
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
        } else if (is_menu_choice(choice, '2')) {
            printf("\n英文单词总数：%lld\n", st->total_words);
        } else if (is_menu_choice(choice, '3')) {
            print_text_summary(st, label);
            print_line_table(st);
        } else if (is_menu_choice(choice, '4')) {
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

/* 两级菜单 */

void menu_save_table(const WordList *list)
{
    char *path;
    const char *target;

    printf("\n===== 8. 保存当前单词表到文件 =====\n");
    if (list == NULL || list->size == 0) {
        printf("提示：单词表为空，无需保存。\n");
        return;
    }
    path = prompt_line("请输入保存路径（直接回车保存为 word_table.txt）：\n> ");
    if (path == NULL) {
        return;
    }
    target = path[0] != '\0' ? path : "word_table.txt";
    if (wl_save_file(list, target) == 0) {
        printf("成功：已将 %d 个单词记录保存到“%s”。\n", list->size, target);
    }
    free(path);
}

void menu_load_table(WordList *list)
{
    char *path;
    const char *target;
    int rows = 0;

    printf("\n===== 9. 从文件导入单词表（重建单链表） =====\n");
    path = prompt_line("请输入单词表路径（直接回车读取 word_table.txt）：\n> ");
    if (path == NULL) {
        return;
    }
    target = path[0] != '\0' ? path : "word_table.txt";
    if (wl_load_file(list, target, &rows) == 0) {
        printf("成功：从“%s”导入 %d 条记录，当前单链表共 %d 个不同单词。\n",
               target, rows, list->size);
    }
    free(path);
}

void menu_data(Document *doc)
{
    TextStats st;
    WordList wa;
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
               wa.size, wl_total(&wa));
        printf("  1. 增加单词\n");
        printf("  2. 删除单词\n");
        printf("  3. 修改单词\n");
        printf("  4. 查询单词\n");
        printf("  5. 显示单词表（可选排序）\n");
        printf("  6. 单词表统计\n");
        printf("  7. 文本统计（大小写 / 单词数量 / 明细 / 另存）\n");
        printf("  8. 保存当前单词表到文件\n");
        printf("  9. 从文件导入单词表（重建单链表）\n");
        printf("  0. 退出（返回数据来源选择）\n");
        choice = prompt_line("请选择：");
        if (choice == NULL) {
            break;
        }
        if (choice[0] == '\0' || choice[1] != '\0') {
            printf("无效的选择。\n");
            free(choice);
            continue;
        }
        switch (choice[0]) {
        case '0':
            free(choice);
            text_stats_free(&st);
            wl_free(&wa);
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
            menu_text_stats(&st, label);
            break;
        case '8':
            free(choice);
            menu_save_table(&wa);
            break;
        case '9':
            free(choice);
            menu_load_table(&wa);
            break;
        default:
            printf("无效的选择。\n");
            free(choice);
            break;
        }
    }
    text_stats_free(&st);
    wl_free(&wa);
}

int menu_source(Document *doc)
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
        if (is_menu_choice(choice, '0')) {
            free(choice);
            return 0;
        } else if (is_menu_choice(choice, '1')) {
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
        } else if (is_menu_choice(choice, '2')) {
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

#ifndef WORD_STATS_NO_MAIN
int main(void)
{
    Document doc;

    doc_init(&doc);
    if (doc.text == NULL) {
        fprintf(stderr, "错误：内存不足，程序无法启动。\n");
        return 1;
    }

    printf("==================================================\n");
    printf("        单词统计与单词表管理系统（单链表）\n");
    printf("==================================================\n");

    while (menu_source(&doc)) {
        menu_data(&doc);
    }

    doc_free(&doc);
    printf("\n感谢使用，程序已结束。\n");
    return 0;
}
#endif /* WORD_STATS_NO_MAIN */
