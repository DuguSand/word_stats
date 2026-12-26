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
#define HIST_TOP_N     10      /* 词频直方图展示前 N 个高频词 */
#define HIST_BAR_MAX   24      /* 直方图最大柱宽 */

/* 单链表结点：每个结点保存一个单词及其出现次数 */
typedef struct WordNode {
    char word[MAX_WORD_LEN];   /* 统一转换为小写后的单词 */
    int  count;                /* 出现次数 */
    struct WordNode *next;     /* 指向下一个结点 */
} WordNode;

/* 单词表：单链表的表头、表尾和结点数；表尾指针便于在尾部 O(1) 追加 */
typedef struct {
    WordNode *head;
    WordNode *tail;
    int size;
} WordList;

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
int collect_words(WordList *list, const char *src);

void wl_init(WordList *list);
void wl_free(WordList *list);
WordNode *wl_node_at(const WordList *list, int index);
int wl_find(const WordList *list, const char *word);
int wl_add_count(WordList *list, const char *word, int count);
int wl_delete_at(WordList *list, int index);
int wl_delete_word(WordList *list, const char *word);
long long wl_total(const WordList *list);
void wl_sort_by_word(WordList *list);
void wl_sort_by_count(WordList *list);
void wl_display(const WordList *list);
void wl_print_histogram(const WordList *list);
void print_table_stats(const WordList *list);
int wl_save_file(const WordList *list, const char *path);
int wl_load_file(WordList *list, const char *path, int *loaded_rows);

void text_stats_init(TextStats *st);
void text_stats_free(TextStats *st);
int ensure_line_capacity(TextStats *st);
int add_line_range(TextStats *st, WordList *list, const char *text, size_t len);
int analyze_document(const Document *doc, TextStats *st, WordList *list);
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
void menu_add_word(WordList *list);
void menu_delete_word(WordList *list);
void menu_modify_word(WordList *list);
void menu_query_word(const WordList *list);
void menu_show_words(WordList *list);
void menu_text_stats(const TextStats *st, const char *label);
void menu_save_table(const WordList *list);
void menu_load_table(WordList *list);
void menu_data(Document *doc);
int menu_source(Document *doc);
int main(void);

#endif /* WORD_STATS_H */
