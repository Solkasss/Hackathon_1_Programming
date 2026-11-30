# Queue Desk

**Команда:** no tokens left · **Група:** AI-13 · **Клієнт:** деканат факультету
**Хакатон:** Epic 7: Ship It (C++ System Challenge 2.0)

Queue Desk — консольна програма електронної черги до вікна деканату. Вона видає талони звичайним (REGULAR) і пільговим (PRIORITY) відвідувачам і викликає їх за правилом «3:1»: пільгові йдуть першими, але не більше трьох поспіль, щоб звичайна черга теж рухалася.

Специфікація: [QD-SPEC-001](docs/QueueDesk_Specification.docx), затверджена за результатами Client Call 25.11.2026.

---

## Зміст

1. [Швидкий старт](#швидкий-старт)
2. [Меню: 10 функцій](#меню-10-функцій)
3. [Правило «3:1»](#правило-31)
4. [Evidence Table (Tech Contract)](#evidence-table-tech-contract)
5. [Тестування](#тестування)
6. [Контрольний сценарій](#контрольний-сценарій)
7. [Граничні випадки](#граничні-випадки)
8. [Додаткові функції X1–X4](#додаткові-функції-x1x4)
9. [Архітектура і структура репозиторію](#архітектура-і-структура-репозиторію)
10. [Вебінтерфейс (опційно)](#вебінтерфейс-опційно)
11. [Команда і ролі](#команда-і-ролі)
12. [Процес розробки](#процес-розробки)
13. [Документи](#документи)

---

## Швидкий старт

**Потрібно:** компілятор із підтримкою C++17 (g++ 9+, clang 10+ або MSVC 2019+). Для збірки через CMake потрібен CMake 3.26+.

### Варіант 1. CMake (рекомендовано)

```bash
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --parallel
./build/queuedesk                    # Windows: build\Debug\queuedesk.exe
ctest --test-dir build --output-on-failure
```

### Варіант 2. Одна команда g++

```bash
g++ -std=c++17 -Wall -Wextra -Isrc src/*.cpp -o queuedesk
./queuedesk
```

### Варіант 3. Однофайлова версія

[`QDesk.cpp`](QDesk.cpp) містить ту саму логіку в одному файлі, у форматі практичних завдань епіків:

```bash
g++ -std=c++17 -Wall -Wextra QDesk.cpp -o qdesk
./qdesk
```

Усі три варіанти збираються **без жодного попередження** з `-Wall -Wextra`.

---

## Меню: 10 функцій

```
========== Queue Desk ==========
At the window: nobody
Waiting: 0 PRIORITY, 0 REGULAR
--------------------------------
 1. Take ticket
 2. Show queues
 3. Call next
 4. People ahead of ticket
 5. Cancel ticket
 6. Find visitor
 7. Record service duration
 8. Statistics
 9. Postpone current
10. Return last served
 0. Exit
```

| № | Пункт меню | Що робить | Функція ядра | Статус |
| --- | --- | --- | --- | --- |
| 1 | Take ticket | Видає талон: ім'я латиницею + тип; номер призначається автоматично від 1 | [`registerVisitor`](src/Operations.cpp#L209) | ✅ повністю |
| 2 | Show queues | Показує обидві черги та прогноз наступних викликів (X2) | [`showQueues`](src/Operations.cpp#L230) | ✅ повністю |
| 3 | Call next | Викликає наступного за правилом «3:1» | [`callNext`](src/Operations.cpp#L46) | ✅ повністю |
| 4 | People ahead of ticket | Рахує, скільки людей перед талоном №N (рекурсія), і орієнтовний час (X1) | [`peopleAhead`](src/Operations.cpp#L80) → [`countAhead`](src/Operations.cpp#L18) | ✅ повністю |
| 5 | Cancel ticket | Скасовує талон, що чекає в черзі; вузол звільняється | [`cancelTicket`](src/Operations.cpp#L240) | ✅ повністю |
| 6 | Find visitor | Шукає за частиною імені без урахування регістру (рекурсія) або за номером (X4) | [`findVisitors`](src/Operations.cpp#L249) | ✅ повністю |
| 7 | Record service duration | Записує тривалість прийому поточного (1–240 хв) | [`recordDuration`](src/Operations.cpp#L265) | ✅ повністю |
| 8 | Statistics | Обслужено, у черзі, середня тривалість; окремо за типами (X3) | [`getStats`](src/Operations.cpp#L286) | ✅ повністю |
| 9 | Postpone current | Відвідувач не з'явився: іде в кінець своєї черги зі збереженням номера | [`postponeCurrent`](src/Operations.cpp#L89) | ✅ повністю |
| 10 | Return last served | Повертає останнього обслуженого на початок його черги; статистика перераховується | [`returnLastServed`](src/Operations.cpp#L105) | ✅ повністю |
| 0 | Exit | Звільняє всі вузли обох черг і стека та завершує програму | [`destroyDesk`](src/DeskState.cpp#L3) | ✅ повністю |

**Підсумок: 10 / 10 функцій виконано повністю.**

### Рішення, узгоджені на Client Call

- Номер талона не змінюється при відкладенні чи поверненні і не використовується повторно після скасування.
- Ім'я: 1–30 символів після обрізання пробілів, лише `A–Z`, `a–z`, пробіл, `-`, `'`; має містити хоча б одну літеру.
- Тривалість: ціле число хвилин від 1 до 240; середнє рахується лише за записаними тривалостями і виводиться як `7.0`.
- Якщо біля вікна хтось є і викликають наступного, попередній стає обслуженим **без** тривалості (у середнє не входить).
- Скасувати можна лише талон, що чекає в черзі (не поточного й не обслуженого).
- Лічильник «3:1» змінює лише пункт 3; неявка (пункт 9) вже рахується як виклик.

---

## Правило «3:1»

```
якщо (викликано ≥ 3 PRIORITY поспіль І REGULAR-черга не порожня) АБО PRIORITY-черга порожня:
    викликати REGULAR, лічильник = 0
інакше:
    викликати PRIORITY, лічильник += 1
```

- Якщо PRIORITY закінчилися раніше, ніж набралося три, викликається REGULAR і лічильник скидається.
- Якщо REGULAR немає, пільгові викликаються далі; щойно з'являється REGULAR, він іде наступним.

Те саме правило рекурсивно імітують [`countAhead`](src/Operations.cpp#L18) (пункт 4) і [`forecastFrom`](src/CallForecast.cpp#L9) (прогноз у пункті 2), не змінюючи черг і лічильника.

---

## Evidence Table (Tech Contract)

Шість вимог Tech Contract (таблиця 4 специфікації) і де саме вони виконані в коді. Перед кожним merge у `main` ці пункти перевіряли під час Code Review і в CI.

| № | Квест (вимога) | Де виконано в коді | Як перевірено |
| --- | --- | --- | --- |
| 1 | **C++17, збірка без попереджень** з `-Wall -Wextra` | [`CMakeLists.txt`](CMakeLists.txt): `CMAKE_CXX_STANDARD 17`, `add_compile_options(-Wall -Wextra)`; [`.github/workflows/ci.yml`](.github/workflows/ci.yml) | Збірка CMake, g++ і `QDesk.cpp`: 0 попереджень; CI на кожен PR |
| 2 | **struct, enum, `operator<<`; без STL-контейнерів** (`std::string` дозволено) | [`struct Visitor`](src/Visitor.h#L10), [`enum class VisitorType`](src/Visitor.h#L5), [`operator<<`](src/Visitor.cpp#L14), [`enum class Result`](src/DeskState.h#L14), [`struct DeskState`](src/DeskState.h#L27) | Пошук `#include <vector/list/map/set/stack/queue/deque/array>` у `src/` і `tests/`: 0 збігів; [`visitor_test.cpp`](tests/visitor_test.cpp) перевіряє формат `#1 Ivan (REGULAR)` |
| 3 | **Дві черги на власних зв'язних списках і стек обслужених (new/delete); усі вузли звільняються при виході** | Черга: [`QNode`/`LinkedQueue`](src/LinkedQueue.h#L4), [`pushBack`](src/LinkedQueue.cpp#L3), [`pushFront`](src/LinkedQueue.cpp#L17), [`popFront`](src/LinkedQueue.cpp#L28), [`removeById`](src/LinkedQueue.cpp#L43), [`clear`](src/LinkedQueue.cpp#L70). Стек: [`SNode`/`Stack`](src/Stack.h#L4), [`push`](src/Stack.cpp#L3), [`pop`](src/Stack.cpp#L11), [`clear`](src/Stack.cpp#L27). Вихід: [`destroyDesk`](src/DeskState.cpp#L3), виклик у [`main`](src/main.cpp#L307) | Тести з `-fsanitize=address,undefined`: 0 витоків і 0 помилок; копіювання черги й стека заборонене (`= delete`) |
| 4 | **Рекурсія**: «скільки перед талоном» і пошук | [`countAhead`](src/Operations.cpp#L18) (пункт 4); [`matchesAt`](src/Operations.cpp#L137), [`containsFrom`](src/Operations.cpp#L152), [`findInQueue`](src/Operations.cpp#L167), [`findInServed`](src/Operations.cpp#L180) (пункт 6); додатково [`forecastFrom`](src/CallForecast.cpp#L9), [`collect`](src/TypeStats.cpp#L6) | Тест-кейси F04 і F06 у [`test_core.cpp`](tests/test_core.cpp): перед №1 — 3, перед №7 — 6 |
| 5 | **Дані лише в пам'яті**, без файлів | Увесь стан — один об'єкт [`DeskState`](src/DeskState.h#L27) у `main` | Пошук `fstream`/`fopen` у `src/`: 0 збігів |
| 6 | **Жодна помилка вводу не ламає програму** | [`readLine`](src/Input.cpp#L19) (`std::getline`), [`parseInt`](src/Input.cpp#L56) (межі `INT_MAX`/`INT_MIN`), `validateName`, `validateDuration` у [`Validation.cpp`](src/Validation.cpp); EOF: [`throw InputClosed`](src/main.cpp#L39) → [`catch`](src/main.cpp#L303) → `destroyDesk` | Ввід `abc`, `5.5`, `99999999999`, порожній рядок, `11`, `-1`, Ctrl+D / Ctrl+Z: програма виводить повідомлення і працює далі; на EOF коректно завершується без витоків (ASan) |

Детальний розбір того, які теми епіків 1–6 використано в коді: [docs/QueueDesk_Epics_Code_Report.docx](docs/QueueDesk_Epics_Code_Report.docx).

---

## Тестування

Три набори автотестів, зареєстровані в CTest і запущені в GitHub Actions на кожен PR у `main`:

| Набір | Файл | Що перевіряє | Перевірок |
| --- | --- | --- | --- |
| `visitor_output` | [`tests/visitor_test.cpp`](tests/visitor_test.cpp) | Формат виводу `operator<<` | — |
| `core_tests` | [`tests/test_core.cpp`](tests/test_core.cpp) | Черга, стек, валідація, F01–F10, контрольний сценарій, інваріанти `size` і `tail` | 2721 |
| `extras_tests` | [`tests/test_extras.cpp`](tests/test_extras.cpp) | `parseInt`, `trimSpaces`, повідомлення, модулі X1–X4 | 1641 |

```bash
ctest --test-dir build --output-on-failure
# 100% tests passed, 0 tests failed out of 3
```

Перевірка пам'яті вручну (AddressSanitizer + UBSan):

```bash
g++ -std=c++17 -Wall -Wextra -fsanitize=address,undefined -Isrc \
    tests/test_core.cpp $(ls src/*.cpp | grep -v main.cpp) -o tests_run
./tests_run
```

Тестування проходило в три кроки: розробник сам перевіряє свій код → QA Lead проганяє тест-кейси (зокрема негативні) → Team Lead робить Code Review і merge.

---

## Контрольний сценарій

Талони: 1 Ivan (REGULAR), 2 Olena (PRIORITY), 3 Petro (REGULAR), 4 Maria (PRIORITY), 5 Oksana (PRIORITY), 6 Taras (PRIORITY), 7 Anna (REGULAR). Кожен рядок виконується з початкового стану (усі сім талонів видано, викликів ще не було).

| Дія | Очікуваний результат | Статус |
| --- | --- | --- |
| Викликати всіх сімох | Порядок: **2, 4, 5, 1, 6, 3, 7** | ✅ |
| Перед талоном 1 | **3** людини (2, 4, 5) | ✅ |
| Перед талоном 7 | **6** людей | ✅ |
| Скасувати талон 5 | Порядок: 2, 4, 6, 1, 3, 7; перед талоном 6 — **2** людини | ✅ |
| Викликати 2, 4, 5 і записати 5, 10, 6 хв | Середня тривалість **7.0** хв | ✅ |
| Те саме + повернути останнього обслуженого (талон 5) | Талон 5 знову перший у PRIORITY; «Обслужено» −1; середнє **7.5** хв | ✅ |
| Викликати всіх сімох + повернути останнього обслуженого | Повертається талон 3 (перший у REGULAR); талон 7 лишається біля вікна | ✅ |

Усі рядки автоматизовано в [`tests/test_core.cpp`](tests/test_core.cpp).

---

## Граничні випадки

Кожен випадок дає зрозуміле повідомлення і не змінює стан:

- порожні черги (пункти 2, 3); порожній стек обслужених (пункт 10);
- немає поточного біля вікна (пункти 7, 9);
- неіснуючий, уже скасований, поточний або обслужений талон (пункти 4, 5);
- немає збігів при пошуку (пункт 6); ще немає записаних тривалостей (пункт 8);
- некоректні символи в імені, кирилиця, порожній рядок, нечислове або дробове значення, переповнення, номер поза меню;
- кінець вводу (EOF, Ctrl+D / Ctrl+Z): програма завершується так само коректно, як через пункт 0.

---

## Додаткові функції X1–X4

Ідеї з [дослідження аналогів](docs/Queue_Desk_дослідження_аналогів_і_ідеї_для_розвитку.docx) (Дія.Черга, ЦНАП, Е-запис МВС, QLess в університетах). Нових пунктів меню вони не додають, а лише розширюють виведення наявних.

| Код | Що дає | Пункт меню | Де в коді |
| --- | --- | --- | --- |
| X1 | Орієнтовний час очікування = люди попереду × середня тривалість | 4 | [`WaitTime.cpp`](src/WaitTime.cpp) |
| X2 | Прогноз порядку викликів («Next calls: 2, 4, 5, 1…») | 2 | [`CallForecast.cpp`](src/CallForecast.cpp) |
| X3 | Статистика окремо для PRIORITY і REGULAR | 8 | [`TypeStats.cpp`](src/TypeStats.cpp) |
| X4 | Пошук і за номером талона | 6 | [`FindById.cpp`](src/FindById.cpp) |

---

## Архітектура і структура репозиторію

Ядро повертає коди `Result`, [`Messages.cpp`](src/Messages.cpp) перетворює їх на текст, а [`main.cpp`](src/main.cpp) лише друкує меню й результати. Тому одне ядро `queuedesk_core` використовують і консоль, і тести, і вебсервер.

```
.
├── CMakeLists.txt          # збірка: queuedesk_core, queuedesk, тести
├── QDesk.cpp               # однофайлова версія тієї самої логіки
├── src/
│   ├── Visitor.h/.cpp      # struct Visitor, enum class VisitorType, operator<<
│   ├── LinkedQueue.h/.cpp  # власна черга на зв'язному списку
│   ├── Stack.h/.cpp        # власний стек обслужених
│   ├── DeskState.h/.cpp    # стан системи, enum class Result, destroyDesk
│   ├── Operations.h/.cpp   # F01–F10, рекурсивні countAhead і пошук
│   ├── Validation.h/.cpp   # перевірка імені й тривалості
│   ├── Input.h/.cpp        # безпечний ввід: readLine, parseInt
│   ├── Messages.h/.cpp     # текст повідомлень для кодів Result
│   ├── WaitTime, CallForecast, TypeStats, FindById   # X1–X4
│   └── main.cpp            # консольне меню 0–10
├── tests/                  # visitor_test, test_core, test_extras
├── server/                 # HTTP API над тим самим ядром (опційно)
├── frontend/               # вебінтерфейс (опційно)
├── Dockerfile              # збірка і деплой вебверсії
├── .github/workflows/ci.yml
└── docs/                   # специфікація, питання клієнту, звіт, дослідження, презентація
```

---

## Вебінтерфейс (опційно)

Поза вимогами ТЗ команда додала HTTP API і вебінтерфейс поверх того самого ядра C++. Консольна програма від цього не залежить і збирається без нього.

```bash
cmake -S . -B build -DQUEUEDESK_BUILD_WEB=ON
cmake --build build --parallel
./build/server/queuedesk_web          # http://127.0.0.1:8080
```

Для деплою (наприклад, на Render) є [`Dockerfile`](Dockerfile): він збирає ядро, проганяє тести й запускає сервер на `$PORT`. Кожен відвідувач сайту працює у своєму окремому сеансі.

---

## Команда і ролі

| Учасник | Роль | Що реалізував |
| --- | --- | --- |
| Соломія Королюк | Team / Tech Lead | Каркас (E1), інтеграція F01–F10, Code Review і merge, документація, frontend, презентація |
| Артем | Validator & QA Lead | Каркас (E1), тест-кейси і тестування F01–F10, допомога з блокерами |
| Павло | Developer 1 — модулі A і C | Пункти 1, 2, 5, 6, 7, 8 (F01, F02, F05, F06, F07, F08) |
| Назар | Developer 2 — модуль B | Пункти 3, 4, 9, 10 (F03, F04, F09, F10) |
| Олена | UI/UX & Product Researcher | Меню й повідомлення, дослідження аналогів (X1–X4), frontend |
| Сергій | Business Analyst & Coordinator | Картки Trello, звітність, CMake + CTest і GitHub Actions |

---

## Процес розробки

| Дата | Етап |
| --- | --- |
| 25.11 | Client Call (14 питань), специфікація QD-SPEC-001 підписана, епіки й картки в Trello |
| 26.11 | Каркас: структури, контракти функцій, збірка C++17 |
| 27.11 | GitHub Actions CI, тест-кейси QA, дослідження аналогів |
| 28.11 | Тести ядра, модуль B |
| 29.11 | Модулі A, C, X1–X4; вебінтерфейс і деплой |
| 30.11 | Однофайлова версія `QDesk.cpp`, README, презентація |

- Кожна задача — окрема гілка, прямі коміти в `main` заборонені.
- Злиття лише через Pull Request після тестів QA, Code Review Team Lead і зеленого CI.
- Картки Trello: Backlog → To Do → In Progress → Code Review / QA → Done.

---

## Документи

| Документ | Файл |
| --- | --- |
| Специфікація QD-SPEC-001 (user stories, критерії приймання, граничні випадки) | [docs/QueueDesk_Specification.docx](docs/QueueDesk_Specification.docx) |
| Питання до Client Call | [docs/QueueDesk_Client_Questions (1).docx](<docs/QueueDesk_Client_Questions (1).docx>) |
| Звіт «теми епіків у коді» | [docs/QueueDesk_Epics_Code_Report.docx](docs/QueueDesk_Epics_Code_Report.docx) |
| Дослідження аналогів і ідеї для розвитку | [docs/Queue_Desk_дослідження_аналогів_і_ідеї_для_розвитку.docx](docs/Queue_Desk_дослідження_аналогів_і_ідеї_для_розвитку.docx) |
| Презентація | [docs/team_presentation_QueueDesk_noTokensLeft_AI-13.pptx](docs/team_presentation_QueueDesk_noTokensLeft_AI-13.pptx) |
