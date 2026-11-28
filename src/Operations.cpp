#include "Operations.h"
#include "Validation.h"

// Module B: F03 callNext, F04 peopleAhead, F09 postponeCurrent, F10 returnLastServed.
// The 3:1 counter changes only inside callNext.

namespace {

LinkedQueue& queueFor(DeskState& d, VisitorType type) {
    if (type == VisitorType::PRIORITY) {
        return d.priority;
    }
    return d.regular;
}

// People who would be called before `id`, using the same rule as callNext.
// Returns -1 when `id` is not waiting. Does not touch the desk.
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

}  // namespace

Result callNext(DeskState& d, Visitor& out) {
    if (isEmpty(d.priority) && isEmpty(d.regular)) {
        return Result::QueuesEmpty;
    }

    // At most three PRIORITY calls in a row while REGULAR still has someone.
    // Any REGULAR call, including one taken because PRIORITY is empty, resets the counter.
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

Result peopleAhead(const DeskState& d, int id, int& ahead) {
    const int n = countAhead(d.priority.head, d.regular.head, d.priorityStreak, id);
    if (n < 0) {
        return Result::NotWaiting;
    }
    ahead = n;
    return Result::OK;
}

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

// ============================================================================
// Modules A and C (Pavlo): F01 registerVisitor, F02 showQueues, F05 cancelTicket,
// F06 findVisitors, F07 recordDuration, F08 getStats.
// ============================================================================

namespace {

char toLowerAscii(char c) {
    if (c >= 'A' && c <= 'Z') {
        return static_cast<char>(c - 'A' + 'a');
    }
    return c;
}

// Whether `part` matches `text` starting at position `pos` (case-insensitive, ASCII). Recursive.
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

// Whether `text` contains `part`, trying start positions recursively.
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

// Recursive search in a waiting queue; returns the number of matches.
int findInQueue(const QNode* node, const std::string& part, std::ostream& os) {
    if (node == nullptr) {
        return 0;
    }
    int found = 0;
    if (containsIgnoreCase(node->data.name, part)) {
        os << node->data << " - waiting\n";
        found = 1;
    }
    return found + findInQueue(node->next, part, os);
}

// Recursive search in the served stack; returns the number of matches.
int findInServed(const SNode* node, const std::string& part, std::ostream& os) {
    if (node == nullptr) {
        return 0;
    }
    int found = 0;
    if (containsIgnoreCase(node->data.name, part)) {
        os << node->data << " - served\n";
        found = 1;
    }
    return found + findInServed(node->next, part, os);
}

void printQueue(const char* title, const LinkedQueue& q, std::ostream& os) {
    os << title << " queue";
    if (isEmpty(q)) {
        os << ": empty\n";
        return;
    }
    os << " (" << q.size << "):\n";
    int pos = 1;
    for (const QNode* node = q.head; node != nullptr; node = node->next) {
        os << "  " << pos << ". " << node->data << "\n";
        ++pos;
    }
}

}  // namespace

// F01: visitor registration. A ticket number is consumed only after successful validation.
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

// F02: show both queues in waiting order.
void showQueues(const DeskState& d, std::ostream& os) {
    if (isEmpty(d.priority) && isEmpty(d.regular)) {
        os << "Both queues are empty.\n";
        return;
    }
    printQueue("PRIORITY", d.priority, os);
    printQueue("REGULAR", d.regular, os);
}

// F05: cancel a ticket waiting in one of the queues. The "3:1" counter is not changed.
Result cancelTicket(DeskState& d, int id) {
    if (removeById(d.priority, id) || removeById(d.regular, id)) {
        return Result::OK;
    }
    return Result::NotWaiting;
}

// F06: recursive case-insensitive search by part of the name.
// Scope: both queues, the visitor at the window, the served stack. Returns the number of matches.
int findVisitors(const DeskState& d, const std::string& part, std::ostream& os) {
    int found = 0;
    found += findInQueue(d.priority.head, part, os);
    found += findInQueue(d.regular.head, part, os);
    if (d.hasCurrent && containsIgnoreCase(d.current.name, part)) {
        os << d.current << " - at the window\n";
        ++found;
    }
    found += findInServed(d.served.top, part, os);
    if (found == 0) {
        os << "No visitors found.\n";
    }
    return found;
}

// F07: record the service duration of the current visitor; they move to the served stack.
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

// F08: statistics. served and waiting are always filled;
// the average is computed only over served visitors with a recorded duration.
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
