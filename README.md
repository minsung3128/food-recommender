# Food Recommender

A program written in C that recommends what to eat today, based on what you ate yesterday, your recent meal history, your own star ratings, and the ingredients you want to avoid. You can also say what you feel like eating today by choosing a category, a main ingredient, and a cooking method. It comes with two front ends that share the same core code: a console version and a clickable Win32 GUI version.

## Download
A ready-to-run Windows build is available on the [Releases](https://github.com/minsung3128/food-recommender/releases) page. Extract the zip, keep `foodrec_gui.exe` next to the `data` folder, and double-click the exe.

Windows may block or warn about the program because it is not code-signed (SmartScreen warning, or a block by Smart App Control). In that case, build it from source (see below).

## Features
- Loads a food database (65 dishes) from a CSV file into a dynamic array (`malloc`/`realloc`)
- Records meals with a date and a star rating (0-5) in a history file
- Recommends the top 3 foods with a score breakdown
- Learns taste from ratings: a rating affects not only the rated food but also foods that share its category, main ingredient, or cooking method
- Avoids repetition: penalizes foods similar to yesterday's meal and foods eaten in the last few days
- Choose what to eat today: pick a category, a main ingredient, and a cooking method before asking for a recommendation (each defaults to "all")
- Excluded attributes: check categories, ingredients, or cooking methods you want to avoid, and matching foods are removed from the recommendations (saved to `data/exclude.txt`)
- Sortable food table in the GUI: click a column title to sort (click again to reverse)
- Add, edit, and delete foods from the GUI; changes are saved to `data/foods.txt`
- Edit and delete meal records in the GUI; deleting asks for confirmation
- Renaming or deleting a food keeps the meal history consistent
- The GUI starts from the exe's own folder, so a double click or a shortcut works

## 1. Motivation
Deciding what to eat every day is tedious, and I tend to repeat the same meals.
I wanted a program that picks for me: it avoids what I ate yesterday, learns
from my own star ratings, and leaves out the foods I do not want to eat.

## 2. Related Work
This project was not built on a specific existing system or paper, and no
related system was studied in depth. For context, recommender systems are
commonly divided into collaborative filtering, which uses the behavior of many
users, and content-based filtering, which uses the attributes of items and the
feedback of one user. This program is closest to the content-based type: each
food has three attributes (category, main ingredient, cooking method), and star
ratings change how much those attributes are liked. It does not use data from
other users.

## 3. Design

### 3.1 Data
Each food has a name, a category, a main ingredient, a cooking method, and calories (approximate values). Each meal record has a date, a food name, and a rating.

`data/foods.txt` has one food per line, in UTF-8, in the order `name,category,ingredient,cooking,kcal`:
```
김치찌개,한식,돼지고기,국물,450
된장찌개,한식,채소,국물,350
```

`data/history.txt` has one meal per line, in UTF-8, in the order `date,food_name,rating`. A rating of 0 means "not rated":
```
2026-11-10,김치찌개,5
2026-11-09,짜장면,3
```

`data/exclude.txt` has one excluded attribute per line, in the order `kind,value`, where kind is `category`, `ingredient`, or `cooking`. The file is created when the first setting is saved:
```
ingredient,해산물
category,양식
```

Meals refer to foods by name instead of by index, so the history stays valid when the food list is reordered. When a food is renamed in the GUI, its meal records are renamed too.

Attribute words are kept consistent, because the recommender compares them as exact strings:

| Field | Values |
|---|---|
| Category | 한식, 중식, 일식, 양식, 분식, 동남아 |
| Ingredient | 돼지고기, 소고기, 닭고기, 해산물, 채소, 면, 밥, 떡, 치즈, 계란, 두부 |
| Cooking | 국물, 볶음, 구이, 튀김, 찜, 조림, 생식 |

### 3.2 Scoring
For every food, the program computes the score below and recommends the highest ones. A food's attributes are its category, main ingredient, and cooking method. For each past meal, `attr` is the number of attributes (0-3) it shares with the candidate food.

| Component | Rule |
|---|---|
| Taste (learned) | `0.1 x (rating - 3) x attr`, plus `0.3 x (rating - 3)` if it is the same food |
| Yesterday penalty | `-0.5 x attr` for yesterday's meal, and `-2.0` more if it is the same food |
| Recent penalty | `-1.0` if the same food was eaten 2-3 days ago |
| Exploration bonus | `+0.5` if the food has never been eaten |

`total = taste + yesterday + recent + explore`

A rating of 5 raises the weight of a food's attributes, a rating of 1 lowers it, and 3 is neutral. All constants are defined with `#define` at the top of `src/recommend.c`, so they can be tuned for experiments.

When two foods have the same score (for example, every food scores 0.5 when the history is empty), they are ordered by name, so the result does not depend on the order of the food list.

### 3.3 Filters and Exclusions
Filters are applied after scoring. `recommend_filtered()` asks the scorer for all foods in score order and keeps the first three that match the category, main ingredient, and cooking method chosen for today (if any) and have none of the excluded categories, ingredients, or cooking methods. The scoring code itself is unchanged, and both front ends use the same function. Ranking is done inside the chosen group, so a food is judged against the other foods that fit today's wish.

## 4. Implementation

```
food-recommender/
├─ data/
│  ├─ foods.txt
│  ├─ history.txt
│  └─ exclude.txt     (created when a setting is saved)
├─ include/
│  ├─ food.h          Food struct, load_foods(), save_foods()
│  ├─ meal.h          Meal struct, load_meals(), append_meal(), save_meals()
│  ├─ recommend.h     Score struct, recommend()
│  └─ exclude.h       Exclusion struct, distinct_values(), recommend_filtered()
├─ src/
│  ├─ food.c          reads and writes foods.txt (dynamic array)
│  ├─ meal.c          reads, appends, and rewrites history.txt
│  ├─ recommend.c     scoring and sorting (qsort)
│  ├─ exclude.c       exclusion list, file I/O, filtered recommendation
│  ├─ main.c          console front end
│  └─ gui.c           Win32 GUI front end (list views, check boxes, drop-down boxes)
└─ README.md
```

The core modules (`food.c`, `meal.c`, `recommend.c`, `exclude.c`) do not depend on any user interface. `main.c` and `gui.c` are two interchangeable front ends, so only one of them is compiled into an executable at a time.

## 5. Results
TBD

## 6. Analysis and Discussion
TBD

### Known Limitations
- Attributes are compared as exact strings, so "돼지고기" and "돼지" count as different ingredients.
- With few or no rated meals, the recommendations mostly reflect the yesterday and recent penalties and the exploration bonus (the cold-start problem), so they are not yet personal.
- The console version can show the excluded attributes but can only change them in the GUI (or by editing `data/exclude.txt`).
- The program uses the Win32 API and runs on Windows 10 or later only.
- The executable is not code-signed, so Windows may warn about it or block it.

### Planned Work
- Manual test scenarios with screenshots for the Results section

## 7. References
No academic papers or external code were used.

Tools and documentation:
- GCC and MSYS2 (compiler and build environment)
- Git and GitHub (version control and hosting)
- Microsoft Win32 API documentation, as the reference for the window and list-view controls used in `src/gui.c`

## Acknowledgements and AI Assistance
This project was developed with an AI assistant (Claude, by Anthropic) in a chat conversation.

The assistant wrote the first versions of the C source code, the data format suggestions, and the text of this README.

The author chose the topic, decided which features to build (taste learning from star ratings, a clickable Win32 GUI, food management, editing and deleting meal records with a confirmation question, excluded attributes, choosing a category, a main ingredient, and a cooking method for the day's recommendation), decided to skip a simulation mode, built and ran the program, tested it, fixed environment and build problems, expanded the food database, and managed the Git repository, issues, and releases.

No code from other people or websites was copied.

## Development Environment
- Windows, VS Code
- gcc 16.2.0 (MSYS2 UCRT64)

## Build and Run
Run all commands from the project root folder, because the data files are opened with relative paths (the GUI switches to the exe's folder by itself).

GUI version:
```
gcc -Iinclude src/gui.c src/food.c src/meal.c src/recommend.c src/exclude.c -o foodrec_gui.exe -mwindows -static -lcomctl32
.\foodrec_gui.exe
```

Console version:
```
gcc -Iinclude src/main.c src/food.c src/meal.c src/recommend.c src/exclude.c -o main.exe
.\main.exe
```

## How to Use (GUI)
1. Click a food in the list on the left. (Click a column title such as the name or calories to sort the list.)
2. Choose a rating and a date (today, yesterday, or 2 days ago) from the drop-down boxes.
3. Click "식사 기록 추가" to save the meal.
4. Click "오늘의 추천 보기" to see the top 3 recommendations with score details.
5. Click "기록 보기" to see all saved meals, newest first. To fix one, click a record, change the date or rating under "기록 관리", and click "기록 수정". To remove it, click "기록 삭제" and confirm.
6. To manage foods, click a food, edit the boxes under "음식 관리", and click "선택 수정"; or fill the boxes and click "음식 추가"; or click "선택 삭제" and confirm.
7. Click "기피 설정" and click the check box of each category, ingredient, or cooking method you want to avoid. Foods that have any checked attribute are left out of the recommendations.
8. Before clicking "오늘의 추천 보기", you can choose a category, a main ingredient, and a cooking method from the three drop-down boxes under the buttons. Leave them on "전체" to see recommendations from all foods.