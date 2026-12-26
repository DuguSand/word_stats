/*
 * tests/test_word_list.c —— 单链表核心模块自动化单元测试（吴越）
 * 覆盖：NULL/空表防护、O(1) 尾插与去重累加、单趟防断链删除（头/中/尾/单结点）、
 * 链表归并排序与 tail 尾指针校准、CSV 持久化保存/重导（含 BOM/CRLF/脏行）、
 * 词频 Top-N 直方图零副作用校验以及 sample_text.txt 语料回归核验。
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "word_stats.h"

static int g_passed = 0;
static int g_failed = 0;

#define EXPECT(cond, msg) do { \
    if (cond) { \
        g_passed++; \
    } else { \
        g_failed++; \
        fprintf(stderr, "[FAIL] %s:%d: %s\n", __FILE__, __LINE__, (msg)); \
    } \
} while (0)

static void verify_list_invariants(const WordList *list)
{
    const WordNode *cur = list->head;
    const WordNode *last = NULL;
    int count = 0;

    while (cur != NULL) {
        last = cur;
        count++;
        cur = cur->next;
    }
    EXPECT(count == list->size, "linked list size matches traversal count");
    if (list->size == 0) {
        EXPECT(list->head == NULL && list->tail == NULL, "empty list has NULL head and tail");
    } else {
        EXPECT(list->head != NULL && list->tail == last, "non-empty list tail points to last node");
    }
}

static void test_null_and_empty_guards(void)
{
    WordList wl;

    wl_init(NULL);
    wl_free(NULL);
    EXPECT(wl_node_at(NULL, 0) == NULL, "wl_node_at(NULL) returns NULL");
    EXPECT(wl_find(NULL, "hello") == -1, "wl_find(NULL) returns -1");
    EXPECT(wl_add_count(NULL, "hello", 1) == 0, "wl_add_count(NULL) returns 0");
    EXPECT(wl_delete_at(NULL, 0) == 0, "wl_delete_at(NULL) returns 0");
    EXPECT(wl_delete_word(NULL, "hello") == 0, "wl_delete_word(NULL) returns 0");
    EXPECT(wl_total(NULL) == 0, "wl_total(NULL) returns 0");

    wl_init(&wl);
    verify_list_invariants(&wl);
    EXPECT(wl_find(&wl, "hello") == -1, "empty list find returns -1");
    EXPECT(wl_add_count(&wl, "", 1) == 0, "empty word rejected");
    EXPECT(wl_add_count(&wl, "hello", 0) == 0, "count <= 0 rejected");
    EXPECT(wl_add_count(&wl, "hello", -3) == 0, "negative count rejected");
    EXPECT(wl_delete_at(&wl, 0) == 0, "delete_at on empty returns 0");
    EXPECT(wl_delete_word(&wl, "hello") == 0, "delete_word on empty returns 0");
    wl_free(&wl);
}

static void test_insert_find_and_delete(void)
{
    WordList wl;
    WordNode *n;

    wl_init(&wl);
    EXPECT(wl_add_count(&wl, "hello", 2) == 1, "insert hello(2)");
    EXPECT(wl_add_count(&wl, "world", 1) == 1, "insert world(1)");
    EXPECT(wl_add_count(&wl, "hello", 3) == 1, "accumulate hello += 3");
    EXPECT(wl_add_count(&wl, "apple", 4) == 1, "insert apple(4)");
    verify_list_invariants(&wl);

    EXPECT(wl.size == 3, "3 unique words");
    EXPECT(wl_total(&wl) == 10, "total count is 10");
    EXPECT(wl_find(&wl, "hello") == 0, "hello at index 0");
    EXPECT(wl_find(&wl, "world") == 1, "world at index 1");
    EXPECT(wl_find(&wl, "apple") == 2, "apple at index 2");
    n = wl_node_at(&wl, 0);
    EXPECT(n != NULL && n->count == 5, "hello count accumulated to 5");
    EXPECT(wl_node_at(&wl, -1) == NULL && wl_node_at(&wl, 3) == NULL, "out-of-range node_at NULL");

    /* 删除中间结点 world */
    EXPECT(wl_delete_word(&wl, "world") == 1, "single-pass delete middle node world");
    verify_list_invariants(&wl);
    EXPECT(wl.size == 2 && wl_find(&wl, "world") == -1, "world removed");

    /* 删除头结点 hello */
    EXPECT(wl_delete_word(&wl, "hello") == 1, "single-pass delete head node hello");
    verify_list_invariants(&wl);
    EXPECT(wl.size == 1 && strcmp(wl.head->word, "apple") == 0, "apple becomes head and tail");

    /* 删除唯一结点（同时为头尾结点），验证 head/tail 归 NULL 并可再次尾插 */
    EXPECT(wl_delete_word(&wl, "apple") == 1, "delete sole node apple");
    verify_list_invariants(&wl);
    EXPECT(wl_add_count(&wl, "reborn", 7) == 1, "insert after emptying list succeeds");
    verify_list_invariants(&wl);
    EXPECT(wl.size == 1 && wl.tail != NULL && strcmp(wl.tail->word, "reborn") == 0, "reborn at tail");

    /* 删除尾结点（两结点场景） */
    EXPECT(wl_add_count(&wl, "last", 2) == 1, "insert tail node last");
    EXPECT(wl_delete_word(&wl, "last") == 1, "delete tail node last");
    verify_list_invariants(&wl);
    EXPECT(wl.size == 1 && strcmp(wl.tail->word, "reborn") == 0, "tail falls back to reborn");
    EXPECT(wl_delete_word(&wl, "nonexist") == 0, "delete missing returns 0");

    wl_free(&wl);
    verify_list_invariants(&wl);
}

static void test_sort_and_tail_recalibration(void)
{
    WordList wl;

    wl_init(&wl);
    wl_add_count(&wl, "delta", 2);
    wl_add_count(&wl, "beta", 5);
    wl_add_count(&wl, "alpha", 5);
    wl_add_count(&wl, "gamma", 1);

    /* 按单词升序排序后继续尾插，验证 tail 校准正确且不丢结点 */
    wl_sort_by_word(&wl);
    verify_list_invariants(&wl);
    EXPECT(strcmp(wl_node_at(&wl, 0)->word, "alpha") == 0, "asc[0] == alpha");
    EXPECT(strcmp(wl_node_at(&wl, 3)->word, "gamma") == 0, "asc[3] == gamma");
    EXPECT(wl_add_count(&wl, "zebra", 3) == 1, "append zebra(3) after asc sort");
    verify_list_invariants(&wl);
    EXPECT(wl.size == 5 && strcmp(wl.tail->word, "zebra") == 0, "zebra appended cleanly at tail");

    /* 按频次降序（同频按字典序） */
    wl_sort_by_count(&wl);
    verify_list_invariants(&wl);
    EXPECT(strcmp(wl_node_at(&wl, 0)->word, "alpha") == 0, "desc[0] == alpha(5)");
    EXPECT(strcmp(wl_node_at(&wl, 1)->word, "beta") == 0, "desc[1] == beta(5)");
    EXPECT(strcmp(wl_node_at(&wl, 2)->word, "zebra") == 0, "desc[2] == zebra(3)");
    EXPECT(strcmp(wl_node_at(&wl, 3)->word, "delta") == 0, "desc[3] == delta(2)");
    EXPECT(strcmp(wl_node_at(&wl, 4)->word, "gamma") == 0, "desc[4] == gamma(1)");

    wl_free(&wl);
}

static void test_persistence_and_histogram_invariance(void)
{
    const char *tmp_path = "tmp_unit_word_table.txt";
    const char *dirty_path = "tmp_unit_dirty_table.txt";
    WordList wl;
    WordList reloaded;
    FILE *fp;
    int rows = 0;

    wl_init(&wl);
    wl_init(&reloaded);
    wl_add_count(&wl, "zebra", 2);
    wl_add_count(&wl, "earth", 5);
    wl_add_count(&wl, "apple", 3);

    /* 验证直方图不破坏原链表顺序 */
    wl_print_histogram(&wl);
    verify_list_invariants(&wl);
    EXPECT(strcmp(wl_node_at(&wl, 0)->word, "zebra") == 0 &&
           strcmp(wl_node_at(&wl, 1)->word, "earth") == 0 &&
           strcmp(wl_node_at(&wl, 2)->word, "apple") == 0,
           "wl_print_histogram preserves original list order");

    /* 正常保存与重新导入 */
    EXPECT(wl_save_file(&wl, tmp_path) == 0, "wl_save_file succeeds");
    EXPECT(wl_load_file(&reloaded, tmp_path, &rows) == 0, "wl_load_file succeeds");
    verify_list_invariants(&reloaded);
    EXPECT(rows == 3 && reloaded.size == 3 && wl_total(&reloaded) == 10, "reloaded 3 rows, total 10");
    EXPECT(strcmp(wl_node_at(&reloaded, 1)->word, "earth") == 0 &&
           wl_node_at(&reloaded, 1)->count == 5, "reloaded earth(5) intact");

    /* 含 UTF-8 BOM、CRLF、注释行、非法行与重复词的容错导入 */
    fp = fopen(dirty_path, "wb");
    EXPECT(fp != NULL, "create dirty test file");
    if (fp != NULL) {
        const unsigned char bom[3] = { 0xEF, 0xBB, 0xBF };
        fwrite(bom, 1, 3, fp);
        fputs("# comment line\r\n\r\nbadline_no_comma\r\nabc1,9\r\nzero,0\r\nAlpha,4\r\nBeta,2\r\nalpha,3\r\n", fp);
        fclose(fp);
    }
    EXPECT(wl_load_file(&reloaded, dirty_path, &rows) == 0, "load dirty BOM+CRLF CSV succeeds");
    verify_list_invariants(&reloaded);
    EXPECT(rows == 3 && reloaded.size == 2 && wl_total(&reloaded) == 9, "dirty CSV merged to 2 nodes, total 9");
    EXPECT(wl_node_at(&reloaded, wl_find(&reloaded, "alpha"))->count == 7, "alpha merged 4+3=7");

    remove(tmp_path);
    remove(dirty_path);
    wl_free(&wl);
    wl_free(&reloaded);
}

static void test_sample_text_regression(void)
{
    Document doc;
    TextStats st;
    WordList wl;
    int idx;

    doc_init(&doc);
    text_stats_init(&st);
    wl_init(&wl);

    if (doc_load_file(&doc, "sample_text.txt") == 0) {
        EXPECT(analyze_document(&doc, &st, &wl) == 1, "analyze sample_text.txt succeeds");
        verify_list_invariants(&wl);
        EXPECT(st.line_count == 9, "sample_text.txt has 9 lines");
        EXPECT(st.total_chars == 601, "sample_text.txt has 601 effective bytes");
        EXPECT(st.total_upper == 9, "sample_text.txt has 9 uppercase letters");
        EXPECT(st.total_lower == 374, "sample_text.txt has 374 lowercase letters");
        EXPECT(st.total_words == 86, "sample_text.txt has 86 total words");
        EXPECT(wl.size == 62 && wl_total(&wl) == 86, "62 unique word nodes, total 86");
        idx = wl_find(&wl, "the");
        EXPECT(idx >= 0 && wl_node_at(&wl, idx)->count == 6, "top word 'the' occurs 6 times");
    }

    wl_free(&wl);
    text_stats_free(&st);
    doc_free(&doc);
}

int main(void)
{
    test_null_and_empty_guards();
    test_insert_find_and_delete();
    test_sort_and_tail_recalibration();
    test_persistence_and_histogram_invariance();
    test_sample_text_regression();

    printf("\n==============================================\n");
    printf("  WordList 单元测试完成：通过 %d 项，失败 %d 项\n", g_passed, g_failed);
    printf("==============================================\n");
    return g_failed == 0 ? 0 : 1;
}
