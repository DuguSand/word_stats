/*
 * word_stats.h —— 单词统计与单词表管理系统 公共头文件
 * 单词统计与单词表管理系统的数据结构、常量与函数声明；
 * 供 word_stats.c（控制台版）与 gui/ 下的图形界面共同使用。
 */
#ifndef WORD_STATS_H
#define WORD_STATS_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_WORD_LEN   64      /* 单个单词最大长度（含 '\0'） */
#define LINE_PRINT_MAX 20      /* 逐行明细最多显示的行数 */
#define PREVIEW_LEN    48      /* 内容预览的最大字节数 */
#define INIT_WORD_CAP  16      /* 单词表初始容量 */

typedef struct {
    char word[MAX_WORD_LEN];   /* 统一转换为小写后的单词 */
    int  count;                /* 出现次数 */
} Word;

typedef struct {
    Word *data;                /* 指向堆上的 Word 数组 */
    int   size;                /* 当前单词数 */
    int   capacity;            /* 当前容量 */
} WordArray;

typedef struct {
    int   line_no;
    long  char_count;
    int   upper_cnt;
    int   lower_cnt;
    int   word_cnt;
    char *raw;
    char *converted;
} LineStat;

typedef struct {
    LineStat *lines;
    int       line_count;
    int       line_cap;
    long long total_chars;
    long long total_upper;
    long long total_lower;
    long long total_words;
} TextStats;

typedef struct {
    char  *text;
    size_t length;
    size_t capacity;
    char  *source;
} Document;

/* ================= 核心函数声明 ================= */

int is_upper_letter(unsigned char ch);
int is_lower_letter(unsigned char ch);
int is_english_letter(unsigned char ch);
char to_lower_letter(unsigned char ch);
void count_and_convert(const char *src, char *dst, int *upper_cnt, int *lower_cnt);
int normalize_word(const char *src, char *dst, size_t size);
int collect_words(WordArray *wa, const char *src);
void wa_init(WordArray *a);
void wa_free(WordArray *a);
int wa_reserve(WordArray *a, int need);
int wa_find(const WordArray *a, const char *word);
int wa_add_count(WordArray *a, const char *word, int count);
int wa_delete_at(WordArray *a, int index);
int wa_delete_word(WordArray *a, const char *word);
long long wa_total(const WordArray *a);
int cmp_word_asc(const void *p, const void *q);
int cmp_count_desc(const void *p, const void *q);
void wa_sort_by_word(WordArray *a);
void wa_sort_by_count(WordArray *a);
void wa_display(const WordArray *a);
void print_table_stats(const WordArray *a);
void text_stats_init(TextStats *st);
void text_stats_free(TextStats *st);
int ensure_line_capacity(TextStats *st);
int add_line_range(TextStats *st, WordArray *wa, const char *text, size_t len);
int analyze_document(const Document *doc, TextStats *st, WordArray *wa);
void print_line_result(const LineStat *ln);
void print_preview(const char *text);
void print_text_summary(const TextStats *st, const char *label);
void print_line_table(const TextStats *st);
int save_converted(const TextStats *st, const char *path);
int read_line(FILE *fp, char **out);
char *prompt_line(const char *prompt);
void copy_text(char *dst, size_t size, const char *src);
int parse_int(const char *s, int *value);
void doc_init(Document *doc);
void doc_free(Document *doc);
int doc_reserve(Document *doc, size_t need);
int doc_set(Document *doc, const char *data, size_t len);
int doc_load_file(Document *doc, const char *path);
int read_count_value(const char *prompt, int *value);
void menu_add_word(WordArray *a);
void menu_delete_word(WordArray *a);
void menu_modify_word(WordArray *a);
void menu_query_word(const WordArray *a);
void menu_show_words(WordArray *a);
void menu_text_stats(const TextStats *st, const char *label);
void menu_data(Document *doc);
int menu_source(Document *doc);
int main(void);

#endif /* WORD_STATS_H */
