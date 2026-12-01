#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <windows.h>
#include "food.h"
#include "meal.h"
#include "recommend.h"
#include "exclude.h"

#define FOODS_PATH   "data/foods.txt"
#define HISTORY_PATH "data/history.txt"
#define EXCLUDE_PATH "data/exclude.txt"

static int read_int(const char *prompt) {
    char buf[64];
    int v;
    printf("%s", prompt);
    if (!fgets(buf, sizeof buf, stdin)) return -1;
    if (sscanf(buf, "%d", &v) != 1) return -1;
    return v;
}

static void date_offset(char *out, int days_ago) {
    time_t t = time(NULL) - (time_t)days_ago * 86400;
    strftime(out, 11, "%Y-%m-%d", localtime(&t));
}

static void list_foods(const Food *foods, int n) {
    for (int i = 0; i < n; i++)
        printf("%2d. %s | %s | %s | %s | %d kcal\n", i + 1,
               foods[i].name, foods[i].category,
               foods[i].ingredient, foods[i].cooking, foods[i].kcal);
}

static void record_meal(const Food *foods, int n) {
    list_foods(foods, n);
    int idx = read_int("먹은 음식 번호: ");
    if (idx < 1 || idx > n) { printf("잘못된 번호입니다.\n"); return; }

    int rating = read_int("별점 (1~5, 0=나중에): ");
    if (rating < 0 || rating > 5) { printf("별점은 0~5입니다.\n"); return; }

    Meal m;
    char buf[64];
    printf("날짜 (엔터=오늘, y=어제, 또는 2026-11-10): ");
    if (!fgets(buf, sizeof buf, stdin)) return;
    buf[strcspn(buf, "\r\n")] = '\0';
    int y, mo, d;
    if (buf[0] == '\0') date_offset(m.date, 0);
    else if (buf[0] == 'y' || buf[0] == 'Y') date_offset(m.date, 1);
    else if (strlen(buf) == 10 && sscanf(buf, "%d-%d-%d", &y, &mo, &d) == 3)
        strcpy(m.date, buf);
    else { printf("날짜 형식이 잘못되었습니다.\n"); return; }

    strcpy(m.food_name, foods[idx - 1].name);
    m.rating = rating;

    if (append_meal(HISTORY_PATH, &m) == 0) printf("기록했습니다.\n");
    else printf("저장에 실패했습니다.\n");
}

static void show_history(void) {
    Meal *meals = NULL;
    int n = load_meals(HISTORY_PATH, &meals);
    if (n <= 0) { printf("기록이 없습니다.\n"); free(meals); return; }
    for (int i = 0; i < n; i++)
        printf("%s | %s | 별점 %d\n", meals[i].date, meals[i].food_name, meals[i].rating);
    free(meals);
}

/* Lets the user pick one value of an attribute by number (0 = any).
   Returns 1 and fills out if a value was chosen, 0 for "any". */
static int pick_value(const Food *foods, int n, int kind, const char *title, char *out) {
    char vals[64][MAX_ATTR];
    int cnt = distinct_values(foods, n, kind, vals, 64);

    printf("\n%s을(를) 고르세요 (0 = 전체)\n", title);
    for (int i = 0; i < cnt; i++) printf("%2d. %s\n", i + 1, vals[i]);

    int c = read_int("번호: ");
    if (c == 0) return 0;
    if (c < 1 || c > cnt) {
        printf("잘못된 번호라 전체로 보겠습니다.\n");
        return 0;
    }
    snprintf(out, MAX_ATTR, "%s", vals[c - 1]);
    return 1;
}

static void show_recommendation(const Food *foods, int n) {
    char wcat[MAX_ATTR], wing[MAX_ATTR], wcook[MAX_ATTR];
    const char *want_cat = pick_value(foods, n, EX_CATEGORY, "분류", wcat) ? wcat : NULL;
    const char *want_ing = pick_value(foods, n, EX_INGREDIENT, "주재료", wing) ? wing : NULL;
    const char *want_cook = pick_value(foods, n, EX_COOKING, "조리법", wcook) ? wcook : NULL;

    int matching = 0;
    for (int i = 0; i < n; i++)
        if (is_wanted(&foods[i], want_cat, want_ing, want_cook)) matching++;
    if (matching == 0) {
        printf("선택한 분류, 주재료, 조리법을 모두 가진 음식이 없습니다.\n");
        return;
    }

    Meal *meals = NULL;
    int nm = load_meals(HISTORY_PATH, &meals);
    if (nm < 0) { printf("기록을 불러오지 못했습니다.\n"); return; }

    Exclusion *ex = NULL;
    int nex = load_exclusions(EXCLUDE_PATH, &ex);
    if (nex < 0) nex = 0;

    int excluded = 0;
    for (int i = 0; i < n; i++)
        if (is_excluded(&foods[i], ex, nex)) excluded++;

    Score top[3];
    int k = recommend_filtered(foods, n, meals, nm, ex, nex,
                               want_cat, want_ing, want_cook, top, 3);
    if (k <= 0) {
        printf("조건에 맞는 음식이 모두 기피 설정으로 제외되었습니다.\n");
        free(meals);
        free(ex);
        return;
    }

    printf("\n오늘의 추천 (기록 %d건 기준", nm);
    if (want_cat || want_ing || want_cook)
        printf(", 분류 %s, 주재료 %s, 조리법 %s",
               want_cat ? want_cat : "전체",
               want_ing ? want_ing : "전체",
               want_cook ? want_cook : "전체");
    if (excluded > 0) printf(", 기피 설정으로 음식 %d개 제외", excluded);
    printf(")\n");
    for (int i = 0; i < k; i++) {
        const Food *f = &foods[top[i].food_index];
        printf("%d위: %s (%s, %s, %s) 총점 %.2f\n", i + 1,
               f->name, f->category, f->ingredient, f->cooking, top[i].total);
        printf("     취향 %+.2f | 어제 %+.2f | 최근 %+.2f | 탐험 %+.2f\n",
               top[i].taste, top[i].yesterday, top[i].recent, top[i].explore);
    }
    free(meals);
    free(ex);
}

static void show_exclusions(void) {
    static const char *kinds[] = { "분류", "재료", "조리법" };
    Exclusion *ex = NULL;
    int n = load_exclusions(EXCLUDE_PATH, &ex);
    if (n <= 0) {
        printf("기피 설정이 없습니다. (설정은 GUI에서 바꿀 수 있습니다)\n");
        free(ex);
        return;
    }
    for (int i = 0; i < n; i++)
        printf("%s: %s\n", kinds[ex[i].kind], ex[i].value);
    free(ex);
}

int main(void) {
    SetConsoleOutputCP(65001);
    SetConsoleCP(65001);

    Food *foods = NULL;
    int n = load_foods(FOODS_PATH, &foods);
    if (n < 0) { printf("Failed to load %s\n", FOODS_PATH); return 1; }

    for (;;) {
        printf("\n[음식 추천 프로그램]\n");
        printf("1. 음식 목록\n2. 식사 기록 추가\n3. 식사 기록 보기\n"
               "4. 오늘의 추천\n5. 기피 설정 보기\n0. 종료\n");
        int menu = read_int("선택: ");
        if (menu == 0) break;
        else if (menu == 1) list_foods(foods, n);
        else if (menu == 2) record_meal(foods, n);
        else if (menu == 3) show_history();
        else if (menu == 4) show_recommendation(foods, n);
        else if (menu == 5) show_exclusions();
        else printf("잘못된 선택입니다.\n");
    }

    free(foods);
    return 0;
}