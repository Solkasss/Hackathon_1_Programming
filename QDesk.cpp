#include <iostream>
#include <iomanip>
#include <sstream>
#include <string>
#include <climits>

// ---------- Константи ----------
const int FORECAST_LIMIT = 10;   // скільки наступних викликів показувати в прогнозі
const int MAX_NAME_MARKS = 3;    // не більше стільки дефісів + апострофів в одному імені

// ---------- Переліки й структури ----------
enum class VisitorType { REGULAR, PRIORITY };

struct Visitor {
    int id = 0;                                 // номер талона
    std::string name;
    VisitorType type = VisitorType::REGULAR;
    bool hasDuration = false;                   // без тривалості відвідувач не враховується в середньому
    int duration = 0;                           // хвилини (1-240), лише якщо hasDuration
};

// Черга: однозвʼязний список
struct QNode {
    Visitor data;
    QNode* next = nullptr;
};

struct LinkedQueue {
    QNode* head = nullptr;
    QNode* tail = nullptr;
    int size = 0;

    LinkedQueue() = default;
    LinkedQueue(const LinkedQueue&) = delete;            // заборона конструктора копіювання
    LinkedQueue& operator=(const LinkedQueue&) = delete; // заборона оператора присвоєння
};

// Обслуговані відвідувачі: стек
struct SNode {
    Visitor data;
    SNode* next = nullptr;
};

struct Stack {
    SNode* top = nullptr;
    int size = 0;

    Stack() = default;
    Stack(const Stack&) = delete; // заборона конструктора копіювання                      
    Stack& operator=(const Stack&) = delete; // заборона оператора присвоєння
};

// Коди результатів основних операцій: ядро не друкує помилки, інтерфейс перетворює коди на текст
enum class Result {
    OK,
    QueuesEmpty,        // F03
    NoCurrent,          // F07, F09
    NotWaiting,         // F04, F05, X1
    NameEmpty,          // F01
    NameTooLong,        // F01
    NameBadChars,       // F01
    DurationOutOfRange, // F07
    NothingToReturn,    // F10
    NoDurationData      // F08, X1, X3
};

struct DeskState {
    LinkedQueue regular;
    LinkedQueue priority;
    Stack served;
    Visitor current;
    bool hasCurrent = false;
    int priorityStreak = 0;
    int nextId = 1;
};

// Кидається, коли ввід закінчився (EOF)
struct InputClosed {};

// ---------- Прототипи функцій ----------

// ввід і перевірки
bool readLine(std::istream& in, std::string& line);
std::string trimSpaces(const std::string& text);
bool isAllDigits(const std::string& text);
bool parseInt(const std::string& text, int& out);
bool isSpaceChar(char c);
bool isDigitChar(char c);
Result validateName(std::string& name);
Result validateDuration(int minutes);
bool isLatinLetter(char c);
bool isAllowedNameChar(char c);

// відвідувач
std::string typeToStr(VisitorType type);
std::ostream& operator<<(std::ostream& os, const Visitor& v);

// черга
void pushBack(LinkedQueue& q, const Visitor& v);
void pushFront(LinkedQueue& q, const Visitor& v);
bool popFront(LinkedQueue& q, Visitor& out);
bool removeById(LinkedQueue& q, int id);
bool isEmpty(const LinkedQueue& q);
void clear(LinkedQueue& q);

// стек
void push(Stack& s, const Visitor& v);
bool pop(Stack& s, Visitor& out);
bool isEmpty(const Stack& s);
void clear(Stack& s);

// вікно обслуговування
void destroyDesk(DeskState& d);
LinkedQueue& queueFor(DeskState& d, VisitorType type);

// основні операції
Result registerVisitor(DeskState& d, const std::string& name, VisitorType type, Visitor& out);
void showQueues(const DeskState& d, std::ostream& os);
Result callNext(DeskState& d, Visitor& out);
Result peopleAhead(const DeskState& d, int id, int& ahead);
Result cancelTicket(DeskState& d, int id);
int findVisitors(const DeskState& d, const std::string& part, std::ostream& os);
Result recordDuration(DeskState& d, int minutes);
Result getStats(const DeskState& d, int& served, int& waiting, double& avg);
Result postponeCurrent(DeskState& d, Visitor& out);
Result returnLastServed(DeskState& d, Visitor& out);
Result estimateWait(const DeskState& d, int id, int& ahead, double& minutes);
int forecastCalls(const DeskState& d, int limit, std::ostream& os);
Result getTypeStats(const DeskState& d, VisitorType type, int& served, double& avg);
int findVisitorById(const DeskState& d, int id, std::ostream& os);

// допоміжні функції
int countAhead(const QNode* priority, const QNode* regular, int streak, int id);
int forecastFrom(const QNode* priority, const QNode* regular, int streak,
                 int left, int printed, std::ostream& os);
void collectTypeStats(const SNode* node, VisitorType type,
                      int& served, int& withDuration, long long& total);
char toLowerAscii(char c);
bool matchesAt(const std::string& text, std::string::size_type pos,
               const std::string& part, std::string::size_type k);
bool containsFrom(const std::string& text, const std::string& part,
                  std::string::size_type pos);
bool containsIgnoreCase(const std::string& text, const std::string& part);
int findNameInQueue(const QNode* node, const std::string& part, std::ostream& os);
int findNameInServed(const SNode* node, const std::string& part, std::ostream& os);
const QNode* findIdInQueue(const QNode* node, int id);
const SNode* findIdInServed(const SNode* node, int id);
void printQueue(const char* title, const LinkedQueue& q, std::ostream& os);

// повідомлення
const char* resultMessage(Result r);

// пункти меню
std::string ask(const char* prompt);
std::string oneDecimal(double value);
bool askTicket(int& id);
void printMenu(const DeskState& d);
void menuTakeTicket(DeskState& d);
void menuShowQueues(const DeskState& d);
void menuCallNext(DeskState& d);
void menuPeopleAhead(const DeskState& d);
void menuCancel(DeskState& d);
void menuFind(const DeskState& d);
void menuRecordDuration(DeskState& d);
void printTypeLine(const DeskState& d, VisitorType type);
void menuStats(const DeskState& d);
void menuPostpone(DeskState& d);
void menuReturn(DeskState& d);
bool handleChoice(DeskState& d, int choice);

int main() {
    DeskState desk;
    try {
        bool running = true;
        while (running) {
            printMenu(desk);
            int choice = -1;
            if (!parseInt(ask("Ваш вибір: "), choice)) {
                std::cout << "Введіть номер пункту меню від 0 до 10.\n";
                continue;
            }
            running = handleChoice(desk, choice);
        }
    } catch (const InputClosed&) {
        std::cout << "\nВвід закінчився.\n";
    }

    // звільняємо памʼять перед виходом
    destroyDesk(desk);
    std::cout << "До побачення!\n";
    return 0;
}


// ---------- Ввід і перевірки ----------

// Читає рядок і прибирає '\r' у кінці; false — тільки коли ввід закінчився
bool readLine(std::istream& in, std::string& line) {
    if (!std::getline(in, line)) {
        line.clear();
        return false;
    }
    if (!line.empty() && line[line.size() - 1] == '\r') {
        line.erase(line.size() - 1);
    }
    return true;
}

std::string trimSpaces(const std::string& text) {
    std::string::size_type begin = 0;
    std::string::size_type end = text.size();
    while (begin < end && isSpaceChar(text[begin])) {
        ++begin;
    }
    while (end > begin && isSpaceChar(text[end - 1])) {
        --end;
    }
    return text.substr(begin, end - begin);
}

bool isAllDigits(const std::string& text) {
    if (text.empty()) {
        return false;
    }
    for (std::string::size_type i = 0; i < text.size(); ++i) {
        if (!isDigitChar(text[i])) {
            return false;
        }
    }
    return true;
}

// Приймає лише [пробіли][+|-]цифри[пробіли] у межах int; при помилці `out` не змінюється
bool parseInt(const std::string& text, int& out) {
    const std::string s = trimSpaces(text);
    if (s.empty()) {
        return false;
    }

    std::string::size_type i = 0;
    bool negative = false;
    if (s[0] == '+' || s[0] == '-') {
        negative = (s[0] == '-');
        i = 1;
    }
    if (i == s.size()) {
        return false;              // лише знак, без цифр
    }

    long long value = 0;
    const long long limit = negative ? -static_cast<long long>(INT_MIN) : INT_MAX;
    for (; i < s.size(); ++i) {
        if (!isDigitChar(s[i])) {
            return false;
        }
        value = value * 10 + (s[i] - '0'); // (s[i] - '0') перетворює символ цифри на реальне число
        if (value > limit) {
            return false;          // переповнення int
        }
    }

    out = static_cast<int>(negative ? -value : value);
    return true;
}

bool isSpaceChar(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

bool isDigitChar(char c) {
    return c >= '0' && c <= '9';
}

// Обрізає імʼя на місці: 1-30 символів, лише A-Z, a-z, пробіл, '-', '\'', хоча б одна літера
Result validateName(std::string& name) {
    std::string::size_type begin = 0;
    std::string::size_type end = name.size();
    while (begin < end && name[begin] == ' ') {
        ++begin;
    }
    while (end > begin && name[end - 1] == ' ') {
        --end;
    }
    name = name.substr(begin, end - begin);

    if (name.empty()) {
        return Result::NameEmpty;
    }
    if (name.size() > 30) {
        return Result::NameTooLong;
    }

    bool hasLetter = false;
    int marks = 0;   // скільки дефісів і апострофів уже було
    for (std::string::size_type i = 0; i < name.size(); ++i) {
        const char c = name[i];
        if (!isAllowedNameChar(c)) {
            return Result::NameBadChars;
        }
        if (isLatinLetter(c)) {
            hasLetter = true;
            continue;
        }
        if (c == ' ') {
            if (i + 1 < name.size() && name[i + 1] == ' ') {   // два пробіли поспіль
                return Result::NameBadChars;
            }
            continue;
        }
        // '-' або '\'': зліва і справа одразу має бути літера
        // (відсікає "a-", "-a", "a--b", "a - b", "O''Neil")
        const bool letterBefore = i > 0 && isLatinLetter(name[i - 1]);
        const bool letterAfter = i + 1 < name.size() && isLatinLetter(name[i + 1]);
        if (!letterBefore || !letterAfter || ++marks > MAX_NAME_MARKS) {
            return Result::NameBadChars;
        }
    }
    if (!hasLetter) {
        return Result::NameBadChars;
    }

    // Перша літера кожного слова (після початку, пробілу, '-' чи '\'') стає великою,
    // решта лишається як введено
    bool wordStart = true;
    for (std::string::size_type i = 0; i < name.size(); ++i) {
        if (wordStart && name[i] >= 'a' && name[i] <= 'z') {
            name[i] = static_cast<char>(name[i] - 'a' + 'A');
        }
        wordStart = (name[i] == ' ' || name[i] == '-' || name[i] == '\'');
    }
    return Result::OK;
}

// Тривалість: ціле число хвилин від 1 до 240
Result validateDuration(int minutes) {
    if (minutes < 1 || minutes > 240) {
        return Result::DurationOutOfRange;
    }
    return Result::OK;
}

// Лише ASCII, тому кирилиця та інші не-ASCII символи відхиляються
bool isLatinLetter(char c) {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

bool isAllowedNameChar(char c) {
    return isLatinLetter(c) || c == ' ' || c == '-' || c == '\'';
}


// ---------- Відвідувач ----------

std::string typeToStr(VisitorType type) {
    if (type == VisitorType::REGULAR) {
        return "REGULAR";
    }
    return "PRIORITY";
}

// Друкує відвідувача як "#<номер> <імʼя> (<ТИП>)"
std::ostream& operator<<(std::ostream& os, const Visitor& v) {
    return os << "#" << v.id << " " << v.name << " (" << typeToStr(v.type) << ")";
}


// ---------- Черга ----------

void pushBack(LinkedQueue& q, const Visitor& v) {
    QNode* node = new QNode;
    node->data = v;
    node->next = nullptr;
    if (q.tail == nullptr) {
        q.head = node;
        q.tail = node;
    } else {
        q.tail->next = node;
        q.tail = node;
    }
    ++q.size;
}

void pushFront(LinkedQueue& q, const Visitor& v) {
    QNode* node = new QNode;
    node->data = v;
    node->next = q.head;
    q.head = node;
    if (q.tail == nullptr) {
        q.tail = node;
    }
    ++q.size;
}

// Забирає першого відвідувача; false, якщо черга порожня
bool popFront(LinkedQueue& q, Visitor& out) {
    if (q.head == nullptr) {
        return false;
    }
    QNode* node = q.head;
    out = node->data;
    q.head = node->next;
    if (q.head == nullptr) {
        q.tail = nullptr;
    }
    delete node;
    --q.size;
    return true;
}

// Вилучає відвідувача з указаним талоном з будь-якого місця черги
bool removeById(LinkedQueue& q, int id) {
    QNode* prev = nullptr;
    QNode* cur = q.head;
    while (cur != nullptr) {
        if (cur->data.id == id) {
            if (prev == nullptr) {
                q.head = cur->next;
            } else {
                prev->next = cur->next;
            }
            if (q.tail == cur) {
                q.tail = prev;
            }
            delete cur;
            --q.size;
            return true;
        }
        prev = cur;
        cur = cur->next;
    }
    return false;
}

bool isEmpty(const LinkedQueue& q) {
    return q.head == nullptr;
}

void clear(LinkedQueue& q) {
    while (q.head != nullptr) {
        QNode* node = q.head;
        q.head = node->next;
        delete node;
    }
    q.tail = nullptr;
    q.size = 0;
}


// ---------- Стек ----------

void push(Stack& s, const Visitor& v) {
    SNode* node = new SNode;
    node->data = v;
    node->next = s.top;
    s.top = node;
    ++s.size;
}

bool pop(Stack& s, Visitor& out) {
    if (s.top == nullptr) {
        return false;
    }
    SNode* node = s.top;
    out = node->data;
    s.top = node->next;
    delete node;
    --s.size;
    return true;
}

bool isEmpty(const Stack& s) {
    return s.top == nullptr;
}

void clear(Stack& s) {
    while (s.top != nullptr) {
        SNode* node = s.top;
        s.top = node->next;
        delete node;
    }
    s.size = 0;
}


// ---------- Вікно обслуговування ----------

// Звільняє всі вузли, очищає вікно й лічильник серії (nextId зберігається); безпечно викликати двічі
void destroyDesk(DeskState& d) {
    clear(d.regular);
    clear(d.priority);
    clear(d.served);
    d.current = Visitor();
    d.hasCurrent = false;
    d.priorityStreak = 0;
}

LinkedQueue& queueFor(DeskState& d, VisitorType type) {
    if (type == VisitorType::PRIORITY) {
        return d.priority;
    }
    return d.regular;
}


// ---------- Основні операції ----------

// F01: номер талона видається лише після успішної перевірки
Result registerVisitor(DeskState& d, const std::string& name, VisitorType type, Visitor& out) {
    std::string clean = name;
    const Result check = validateName(clean);
    if (check != Result::OK) {
        return check;
    }

    Visitor v;
    v.id = d.nextId;
    v.name = clean;
    v.type = type;
    v.hasDuration = false;
    v.duration = 0;

    pushBack(queueFor(d, type), v);
    ++d.nextId;
    out = v;
    return Result::OK;
}

// F02: обидві черги в порядку очікування
void showQueues(const DeskState& d, std::ostream& os) {
    if (isEmpty(d.priority) && isEmpty(d.regular)) {
        os << "Обидві черги порожні.\n";
        return;
    }
    printQueue("PRIORITY", d.priority, os);
    printQueue("REGULAR", d.regular, os);
}

// F03: лічильник правила 3:1 змінюється лише тут
Result callNext(DeskState& d, Visitor& out) {
    if (isEmpty(d.priority) && isEmpty(d.regular)) {
        return Result::QueuesEmpty;
    }

    // не більше трьох викликів PRIORITY поспіль, поки в REGULAR хтось є; будь-який виклик REGULAR скидає лічильник
    const bool regularTurn =
        (d.priorityStreak >= 3 && !isEmpty(d.regular)) || isEmpty(d.priority);

    LinkedQueue& source = regularTurn ? d.regular : d.priority;
    Visitor next;
    if (!popFront(source, next)) {
        return Result::QueuesEmpty;
    }

    if (d.hasCurrent) {
        push(d.served, d.current);
        d.current = Visitor();
        d.hasCurrent = false;
    }

    if (regularTurn) {
        d.priorityStreak = 0;
    } else {
        ++d.priorityStreak;
    }

    d.current = next;
    d.hasCurrent = true;
    out = next;
    return Result::OK;
}

// F04: скільки людей буде викликано перед талоном `id`
Result peopleAhead(const DeskState& d, int id, int& ahead) {
    const int n = countAhead(d.priority.head, d.regular.head, d.priorityStreak, id);
    if (n < 0) {
        return Result::NotWaiting;
    }
    ahead = n;
    return Result::OK;
}

// F05: лічильник правила 3:1 не змінюється
Result cancelTicket(DeskState& d, int id) {
    if (removeById(d.priority, id) || removeById(d.regular, id)) {
        return Result::OK;
    }
    return Result::NotWaiting;
}

// F06: пошук без урахування регістру в обох чергах, біля вікна і в стеку обслугованих
int findVisitors(const DeskState& d, const std::string& part, std::ostream& os) {
    int found = 0;
    found += findNameInQueue(d.priority.head, part, os);
    found += findNameInQueue(d.regular.head, part, os);
    if (d.hasCurrent && containsIgnoreCase(d.current.name, part)) {
        os << d.current << " - біля вікна\n";
        ++found;
    }
    found += findNameInServed(d.served.top, part, os);
    if (found == 0) {
        os << "Відвідувачів не знайдено.\n";
    }
    return found;
}

// F07: записує тривалість і переносить поточного відвідувача в стек обслугованих
Result recordDuration(DeskState& d, int minutes) {
    if (!d.hasCurrent) {
        return Result::NoCurrent;
    }
    const Result check = validateDuration(minutes);
    if (check != Result::OK) {
        return check;
    }

    Visitor done = d.current;
    done.hasDuration = true;
    done.duration = minutes;
    push(d.served, done);

    d.current = Visitor();
    d.hasCurrent = false;
    return Result::OK;
}

// F08: середнє лише за обслугованими із записаною тривалістю
Result getStats(const DeskState& d, int& served, int& waiting, double& avg) {
    served = d.served.size;
    waiting = d.priority.size + d.regular.size;

    int withDuration = 0;
    long long total = 0;
    for (const SNode* node = d.served.top; node != nullptr; node = node->next) {
        if (node->data.hasDuration) {
            total += node->data.duration;
            ++withDuration;
        }
    }

    if (withDuration == 0) {
        avg = 0.0;
        return Result::NoDurationData;
    }
    avg = static_cast<double>(total) / withDuration;
    return Result::OK;
}

// F09: поточний відвідувач іде в кінець своєї черги
Result postponeCurrent(DeskState& d, Visitor& out) {
    if (!d.hasCurrent) {
        return Result::NoCurrent;
    }

    Visitor back = d.current;
    back.hasDuration = false;
    back.duration = 0;
    pushBack(queueFor(d, back.type), back);

    d.current = Visitor();
    d.hasCurrent = false;
    out = back;
    return Result::OK;
}

// F10: останній обслугований повертається на початок своєї черги
Result returnLastServed(DeskState& d, Visitor& out) {
    if (isEmpty(d.served)) {
        return Result::NothingToReturn;
    }

    Visitor back;
    if (!pop(d.served, back)) {
        return Result::NothingToReturn;
    }

    back.hasDuration = false;
    back.duration = 0;
    pushFront(queueFor(d, back.type), back);
    out = back;
    return Result::OK;
}

// X1: очікування = люди попереду * середня тривалість (minutes = 0, якщо середнього ще немає)
Result estimateWait(const DeskState& d, int id, int& ahead, double& minutes) {
    int people = 0;
    const Result where = peopleAhead(d, id, people);
    if (where != Result::OK) {
        return where;
    }
    ahead = people;

    int served = 0;
    int waiting = 0;
    double avg = 0.0;
    if (getStats(d, served, waiting, avg) != Result::OK) {
        minutes = 0.0;
        return Result::NoDurationData;
    }

    minutes = people * avg;
    return Result::OK;
}

// X2: друкує не більше `limit` наступних номерів; повертає, скільки надруковано
int forecastCalls(const DeskState& d, int limit, std::ostream& os) {
    return forecastFrom(d.priority.head, d.regular.head, d.priorityStreak, limit, 0, os);
}

// X3: обслуговані цього типу й середнє за тими, хто має записану тривалість
Result getTypeStats(const DeskState& d, VisitorType type, int& served, double& avg) {
    int count = 0;
    int withDuration = 0;
    long long total = 0;
    collectTypeStats(d.served.top, type, count, withDuration, total);

    served = count;
    if (withDuration == 0) {
        avg = 0.0;
        return Result::NoDurationData;
    }
    avg = static_cast<double>(total) / withDuration;
    return Result::OK;
}

// X4: друкує відвідувача з його статусом; повертає 0 або 1
int findVisitorById(const DeskState& d, int id, std::ostream& os) {
    const QNode* waiting = findIdInQueue(d.priority.head, id);
    if (waiting == nullptr) {
        waiting = findIdInQueue(d.regular.head, id);
    }
    if (waiting != nullptr) {
        os << waiting->data << " - очікує\n";
        return 1;
    }

    if (d.hasCurrent && d.current.id == id) {
        os << d.current << " - біля вікна\n";
        return 1;
    }

    const SNode* served = findIdInServed(d.served.top, id);
    if (served != nullptr) {
        os << served->data << " - обслуговано\n";
        return 1;
    }

    os << "Відвідувача з талоном #" << id << " немає.\n";
    return 0;
}


// ---------- Допоміжні функції ----------

// Рекурсивно: те саме правило, що й у callNext; -1, якщо `id` не очікує
int countAhead(const QNode* priority, const QNode* regular, int streak, int id) {
    const bool regularTurn = (streak >= 3 && regular != nullptr) || priority == nullptr;
    if (regularTurn) {
        if (regular == nullptr) {
            return -1;
        }
        if (regular->data.id == id) {
            return 0;
        }
        const int rest = countAhead(priority, regular->next, 0, id);
        if (rest < 0) {
            return -1;
        }
        return rest + 1;
    }

    if (priority->data.id == id) {
        return 0;
    }
    const int rest = countAhead(priority->next, regular, streak + 1, id);
    if (rest < 0) {
        return -1;
    }
    return rest + 1;
}

// Рекурсивно: один крок — один змодельований виклик; рухаються лише локальні вказівники й копія лічильника
int forecastFrom(const QNode* priority, const QNode* regular, int streak,
                 int left, int printed, std::ostream& os) {
    if (left <= 0 || (priority == nullptr && regular == nullptr)) {
        return printed;
    }

    const bool regularTurn = (streak >= 3 && regular != nullptr) || priority == nullptr;
    const QNode* called = regularTurn ? regular : priority;

    if (printed > 0) {
        os << ", ";
    }
    os << called->data.id;

    if (regularTurn) {
        return forecastFrom(priority, regular->next, 0, left - 1, printed + 1, os);
    }
    return forecastFrom(priority->next, regular, streak + 1, left - 1, printed + 1, os);
}

// Рекурсивно: обходить стек від вершини до дна
void collectTypeStats(const SNode* node, VisitorType type,
                      int& served, int& withDuration, long long& total) {
    if (node == nullptr) {
        return;
    }
    if (node->data.type == type) {
        ++served;
        if (node->data.hasDuration) {
            ++withDuration;
            total += node->data.duration;
        }
    }
    collectTypeStats(node->next, type, served, withDuration, total);
}

char toLowerAscii(char c) {
    if (c >= 'A' && c <= 'Z') {
        return static_cast<char>(c - 'A' + 'a');
    }
    return c;
}

// Рекурсивно: чи збігається `part` з `text` на позиції `pos`
bool matchesAt(const std::string& text, std::string::size_type pos,
               const std::string& part, std::string::size_type k) {
    if (k == part.size()) {
        return true;
    }
    if (pos + k >= text.size()) {
        return false;
    }
    if (toLowerAscii(text[pos + k]) != toLowerAscii(part[k])) {
        return false;
    }
    return matchesAt(text, pos, part, k + 1);
}

// Рекурсивно: чи містить `text` рядок `part`, починаючи з `pos`
bool containsFrom(const std::string& text, const std::string& part, std::string::size_type pos) {
    if (part.size() > text.size() || pos > text.size() - part.size()) {
        return false;
    }
    if (matchesAt(text, pos, part, 0)) {
        return true;
    }
    return containsFrom(text, part, pos + 1);
}

bool containsIgnoreCase(const std::string& text, const std::string& part) {
    return containsFrom(text, part, 0);
}

int findNameInQueue(const QNode* node, const std::string& part, std::ostream& os) {
    if (node == nullptr) {
        return 0;
    }
    int found = 0;
    if (containsIgnoreCase(node->data.name, part)) {
        os << node->data << " - очікує\n";
        found = 1;
    }
    return found + findNameInQueue(node->next, part, os);
}

int findNameInServed(const SNode* node, const std::string& part, std::ostream& os) {
    if (node == nullptr) {
        return 0;
    }
    int found = 0;
    if (containsIgnoreCase(node->data.name, part)) {
        os << node->data << " - обслуговано\n";
        found = 1;
    }
    return found + findNameInServed(node->next, part, os);
}

// Зупиняється на першому збігу, бо номери талонів унікальні
const QNode* findIdInQueue(const QNode* node, int id) {
    if (node == nullptr) {
        return nullptr;
    }
    if (node->data.id == id) {
        return node;
    }
    return findIdInQueue(node->next, id);
}

const SNode* findIdInServed(const SNode* node, int id) {
    if (node == nullptr) {
        return nullptr;
    }
    if (node->data.id == id) {
        return node;
    }
    return findIdInServed(node->next, id);
}

void printQueue(const char* title, const LinkedQueue& q, std::ostream& os) {
    os << "Черга " << title;
    if (isEmpty(q)) {
        os << ": порожня\n";
        return;
    }
    os << " (" << q.size << "):\n";
    int pos = 1;
    for (const QNode* node = q.head; node != nullptr; node = node->next) {
        os << "  " << pos << ". " << node->data << "\n";
        ++pos;
    }
}


// ---------- Повідомлення ----------

const char* resultMessage(Result r) {
    switch (r) {
        case Result::OK:
            return "Готово.";
        case Result::QueuesEmpty:
            return "Обидві черги порожні, нікого викликати.";
        case Result::NoCurrent:
            return "Зараз біля вікна нікого немає.";
        case Result::NotWaiting:
            return "Цей талон не очікує в жодній черзі.";
        case Result::NameEmpty:
            return "Імʼя не може бути порожнім.";
        case Result::NameTooLong:
            return "Імʼя задовге: максимум 30 символів.";
        case Result::NameBadChars:
            return "Імʼя може містити лише латинські літери, одинарні пробіли, дефіс (-) і апостроф ('); дефіс чи апостроф мають стояти між двома літерами (не більше 3 на імʼя).";
        case Result::DurationOutOfRange:
            return "Тривалість має бути цілим числом хвилин від 1 до 240.";
        case Result::NothingToReturn:
            return "Немає обслугованих відвідувачів для повернення.";
        case Result::NoDurationData:
            return "Тривалості обслуговування ще не записано.";
    }
    return "Невідомий результат.";
}


// ---------- Пункти меню ----------

// Друкує підказку й читає рядок; кидає InputClosed, коли ввід закінчився
std::string ask(const char* prompt) {
    std::cout << prompt;
    std::string line;
    if (!readLine(std::cin, line)) {
        throw InputClosed(); // ввід закінчився: виходимо одразу в main (catch)
    }
    return line;
}

// Число з однією цифрою після крапки: 7.0, 7.5
std::string oneDecimal(double value) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(1) << value;
    return out.str();
}

bool askTicket(int& id) {
    if (!parseInt(ask("Номер талона: "), id)) {
        std::cout << "Номер талона має бути цілим числом.\n";
        return false;
    }
    return true;
}

void printMenu(const DeskState& d) {
    std::cout << "\n========== Електронна черга ==========\n";
    if (d.hasCurrent) {
        std::cout << "Біля вікна: " << d.current << "\n";
    } else {
        std::cout << "Біля вікна: нікого\n";
    }
    std::cout << "Очікують: " << d.priority.size << " PRIORITY, " << d.regular.size << " REGULAR\n"
              << "--------------------------------------\n"
              << " 1. Взяти талон\n"
              << " 2. Показати черги\n"
              << " 3. Викликати наступного\n"
              << " 4. Скільки людей перед талоном\n"
              << " 5. Скасувати талон\n"
              << " 6. Знайти відвідувача\n"
              << " 7. Записати тривалість обслуговування\n"
              << " 8. Статистика\n"
              << " 9. Відкласти поточного\n"
              << "10. Повернути останнього обслугованого\n"
              << " 0. Вийти\n";
}

// Пункт 1 (F01): спершу перевіряємо імʼя, щоб не питати тип для некоректного імені
void menuTakeTicket(DeskState& d) {
    std::string name = ask("Імʼя відвідувача (латинськими літерами): ");
    std::string check = name;
    const Result nameCheck = validateName(check);
    if (nameCheck != Result::OK) {
        std::cout << resultMessage(nameCheck) << "\n";
        return;
    }

    int choice = 0;
    if (!parseInt(ask("Тип (1 - REGULAR, 2 - PRIORITY): "), choice) || (choice != 1 && choice != 2)) {
        std::cout << "Некоректний тип: введіть 1 або 2. Талон не видано.\n";
        return;
    }
    const VisitorType type = (choice == 2) ? VisitorType::PRIORITY : VisitorType::REGULAR;

    Visitor v;
    const Result r = registerVisitor(d, name, type, v);
    if (r != Result::OK) {
        std::cout << resultMessage(r) << "\n";
        return;
    }
    std::cout << "Талон видано: " << v << "\n";
}

// Пункт 2 (F02 + X2): черги і прогноз порядку викликів
void menuShowQueues(const DeskState& d) {
    showQueues(d, std::cout);
    const int waiting = d.priority.size + d.regular.size;
    if (waiting == 0) {
        return;
    }
    std::cout << "Наступні виклики: ";
    const int shown = forecastCalls(d, FORECAST_LIMIT, std::cout);
    if (shown < waiting) {
        std::cout << ", ...";
    }
    std::cout << "\n";
}

// Пункт 3 (F03): попереднього відвідувача біля вікна закриваємо без тривалості
void menuCallNext(DeskState& d) {
    const bool hadCurrent = d.hasCurrent;
    const Visitor previous = d.current;

    Visitor v;
    const Result r = callNext(d, v);
    if (r != Result::OK) {
        std::cout << resultMessage(r) << "\n";
        if (d.hasCurrent) {
            std::cout << "Досі біля вікна: " << d.current << "\n";
        }
        return;
    }
    if (hadCurrent) {
        std::cout << "Закрито без тривалості: " << previous << "\n";
    }
    std::cout << "Тепер біля вікна: " << v << "\n";
}

// Пункт 4 (F04 + X1): люди попереду й орієнтовний час очікування
void menuPeopleAhead(const DeskState& d) {
    int id = 0;
    if (!askTicket(id)) {
        return;
    }
    int ahead = 0;
    double minutes = 0.0;
    const Result r = estimateWait(d, id, ahead, minutes);
    if (r == Result::NotWaiting) {
        std::cout << resultMessage(r) << "\n";
        return;
    }
    std::cout << "Людей перед #" << id << ": " << ahead << "\n";
    if (r == Result::OK) {
        std::cout << "Орієнтовне очікування: ~" << oneDecimal(minutes) << " хв\n";
    } else {
        std::cout << "Орієнтовне очікування: невідомо (тривалості обслуговування ще не записано)\n";
    }
}

// Пункт 5 (F05)
void menuCancel(DeskState& d) {
    int id = 0;
    if (!askTicket(id)) {
        return;
    }
    const Result r = cancelTicket(d, id);
    if (r == Result::OK) {
        std::cout << "Талон #" << id << " скасовано.\n";
    } else {
        std::cout << resultMessage(r) << "\n";
    }
}

// Пункт 6 (F06 + X4): в імені немає цифр, тому запит лише з цифр — це номер талона
void menuFind(const DeskState& d) {
    const std::string query = trimSpaces(ask("Імʼя (або його частина) чи номер талона: "));
    if (query.empty()) {
        std::cout << "Текст пошуку не може бути порожнім.\n";
        return;
    }
    if (isAllDigits(query)) {
        int id = 0;
        if (!parseInt(query, id)) {
            std::cout << "Номер талона завеликий.\n";
            return;
        }
        findVisitorById(d, id, std::cout);
        return;
    }
    findVisitors(d, query, std::cout);
}

// Пункт 7 (F07): спершу перевіряємо вікно, щоб не питати тривалість даремно
void menuRecordDuration(DeskState& d) {
    if (!d.hasCurrent) {
        std::cout << resultMessage(Result::NoCurrent) << "\n";
        return;
    }
    int minutes = 0;
    if (!parseInt(ask("Тривалість обслуговування в хвилинах (1-240): "), minutes)) {
        std::cout << resultMessage(Result::DurationOutOfRange) << "\n";
        return;
    }
    const Visitor who = d.current;
    const Result r = recordDuration(d, minutes);
    if (r != Result::OK) {
        std::cout << resultMessage(r) << "\n";
        return;
    }
    std::cout << "Записано " << minutes << " хв для " << who << ". Вікно вільне.\n";
}

void printTypeLine(const DeskState& d, VisitorType type) {
    int served = 0;
    double avg = 0.0;
    const Result r = getTypeStats(d, type, served, avg);
    std::cout << "  " << typeToStr(type) << ": обслуговано " << served << ", середнє ";
    if (r == Result::OK) {
        std::cout << oneDecimal(avg) << " хв\n";
    } else {
        std::cout << "немає даних\n";
    }
}

// Пункт 8 (F08 + X3): статистика, також за типами відвідувачів
void menuStats(const DeskState& d) {
    int served = 0;
    int waiting = 0;
    double avg = 0.0;
    const Result r = getStats(d, served, waiting, avg);
    std::cout << "Обслуговано: " << served << "\n"
              << "Очікують: " << waiting << "\n"
              << "Середня тривалість: ";
    if (r == Result::OK) {
        std::cout << oneDecimal(avg) << " хв\n";
    } else {
        std::cout << resultMessage(r) << "\n";
    }
    std::cout << "За типами:\n";
    printTypeLine(d, VisitorType::PRIORITY);
    printTypeLine(d, VisitorType::REGULAR);
}

// Пункт 9 (F09)
void menuPostpone(DeskState& d) {
    Visitor v;
    const Result r = postponeCurrent(d, v);
    if (r != Result::OK) {
        std::cout << resultMessage(r) << "\n";
        return;
    }
    std::cout << "Відкладено в кінець черги " << typeToStr(v.type) << ": " << v << "\n";
}

// Пункт 10 (F10)
void menuReturn(DeskState& d) {
    Visitor v;
    const Result r = returnLastServed(d, v);
    if (r != Result::OK) {
        std::cout << resultMessage(r) << "\n";
        return;
    }
    std::cout << "Повернено на початок черги " << typeToStr(v.type) << ": " << v << "\n";
}

// Повертає false, коли програма має завершитися (пункт 0)
bool handleChoice(DeskState& d, int choice) {
    switch (choice) {
        case 0:  return false;
        case 1:  menuTakeTicket(d); break;
        case 2:  menuShowQueues(d); break;
        case 3:  menuCallNext(d); break;
        case 4:  menuPeopleAhead(d); break;
        case 5:  menuCancel(d); break;
        case 6:  menuFind(d); break;
        case 7:  menuRecordDuration(d); break;
        case 8:  menuStats(d); break;
        case 9:  menuPostpone(d); break;
        case 10: menuReturn(d); break;
        default: std::cout << "Такого пункту немає: оберіть 0-10.\n"; break;
    }
    return true;
}
