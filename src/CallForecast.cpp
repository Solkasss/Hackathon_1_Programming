#include "CallForecast.h"

namespace {

// One step = one simulated call using the same rule as callNext:
// REGULAR if there were already 3+ PRIORITY calls in a row and a REGULAR is waiting,
// or if the PRIORITY queue is empty. The queues are not modified: we only advance
// local pointers and a copy of the counter.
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

}  // namespace

int forecastCalls(const DeskState& d, int limit, std::ostream& os) {
    return forecastFrom(d.priority.head, d.regular.head, d.priorityStreak, limit, 0, os);
}
