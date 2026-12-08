/*
 * 《C语言程序设计(强)》课程研讨报告 —— 选题4：统计单词数量
 * 功能：
 *   1. 输入一行任意字符，统计其中大写字母与小写字母的个数并分别输出；
 *   2. 将所有英文字母进行大小写互换，数字、符号、空格、中文等非字母字符保持不变并重新输出；
 *   3. 基于状态标志法统计该行字符中英文单词的数量。
 */

#include <stdio.h>
#include <string.h>

#define MAX_LEN 1024

/* 判断是否为大写英文字母 */
int is_upper_letter(unsigned char ch)
{
    return (ch >= 'A' && ch <= 'Z');
}

/* 判断是否为小写英文字母 */
int is_lower_letter(unsigned char ch)
{
    return (ch >= 'a' && ch <= 'z');
}

/* 判断是否为英文字母 */
int is_english_letter(unsigned char ch)
{
    return is_upper_letter(ch) || is_lower_letter(ch);
}

/* 去除 fgets 读入的字符串末尾的换行符与回车符 */
void remove_newline(char *str)
{
    size_t len = strlen(str);
    while (len > 0 && (str[len - 1] == '\n' || str[len - 1] == '\r')) {
        str[len - 1] = '\0';
        len--;
    }
}

/* 清空标准输入缓冲区中当前行剩余的字符（防止超长输入影响后续读取） */
void clear_rest_of_line(void)
{
    int ch;
    while ((ch = getchar()) != '\n' && ch != EOF) {
        /* 丢弃超出缓冲区长度的剩余字符 */
    }
}

/*
 * 功能1 & 功能2：统计大小写字母个数，并将字母大小写互换
 * 参数：
 *   src       - 原始输入字符串
 *   dst       - 大小写转换后的输出字符串
 *   upper_cnt - 输出参数，保存原字符串中大写字母个数
 *   lower_cnt - 输出参数，保存原字符串中小写字母个数
 */
void count_and_convert(const char *src, char *dst, int *upper_cnt, int *lower_cnt)
{
    int i = 0;
    *upper_cnt = 0;
    *lower_cnt = 0;

    while (src[i] != '\0') {
        unsigned char ch = (unsigned char)src[i];

        if (is_upper_letter(ch)) {
            (*upper_cnt)++;
            dst[i] = (char)(ch + ('a' - 'A'));  /* 大写转小写 */
        } else if (is_lower_letter(ch)) {
            (*lower_cnt)++;
            dst[i] = (char)(ch - ('a' - 'A'));  /* 小写转大写 */
        } else {
            dst[i] = src[i];                    /* 数字、符号、空格、中文等原样保留 */
        }
        i++;
    }
    dst[i] = '\0';
}

/*
 * 功能3：统计英文单词数量
 * 思路：使用状态标志 in_word（0表示当前在单词外，1表示当前在单词内）
 *       仅当状态由 0 变为 1（遇到一个新单词的首字母）时，单词计数加 1
 */
int count_words(const char *str)
{
    int i = 0;
    int word_cnt = 0;
    int in_word = 0;

    while (str[i] != '\0') {
        unsigned char ch = (unsigned char)str[i];

        if (is_english_letter(ch)) {
            if (!in_word) {
                word_cnt++;
                in_word = 1;
            }
        } else {
            in_word = 0;
        }
        i++;
    }

    return word_cnt;
}

int main(void)
{
    char input[MAX_LEN];
    char converted[MAX_LEN];
    char choice[16];

    printf("==================================================\n");
    printf("          一行字符统计与大小写转换程序\n");
    printf("==================================================\n");

    while (1) {
        int upper_cnt = 0;
        int lower_cnt = 0;
        int word_cnt = 0;
        size_t raw_len = 0;
        int truncated = 0;

        printf("\n请输入一行任意字符（可含字母、数字、符号、空格、中文）：\n> ");
        if (fgets(input, sizeof(input), stdin) == NULL) {
            break;  /* 读到文件结束符 EOF 时正常退出 */
        }

        raw_len = strlen(input);
        if (raw_len == MAX_LEN - 1 && input[raw_len - 1] != '\n') {
            truncated = 1;
            clear_rest_of_line();
        }
        remove_newline(input);

        /* 执行核心统计与转换 */
        count_and_convert(input, converted, &upper_cnt, &lower_cnt);
        word_cnt = count_words(input);

        /* 输出统计与转换结果 */
        printf("\n-------------------- 统计结果 --------------------\n");
        if (truncated) {
            printf("提示：输入超出最大长度（%d字节），仅统计前%d字节。\n",
                   MAX_LEN - 1, MAX_LEN - 1);
        }
        printf("原始字符串：%s\n", input);
        printf("大写字母个数：%d\n", upper_cnt);
        printf("小写字母个数：%d\n", lower_cnt);
        printf("大小写转换后：%s\n", converted);
        printf("英文单词数量：%d\n", word_cnt);
        printf("--------------------------------------------------\n");

        printf("是否继续输入下一行？(y继续 / n退出): ");
        if (fgets(choice, sizeof(choice), stdin) == NULL) {
            break;
        }
        if (strchr(choice, '\n') == NULL) {
            clear_rest_of_line();
        }
        if (choice[0] != 'y' && choice[0] != 'Y') {
            break;
        }
    }

    printf("\n感谢使用，程序已结束。\n");
    return 0;
}
