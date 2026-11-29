#include "FindById.h"

namespace {

// Recursive search in a queue: stops at the first match since ticket numbers are unique.
const QNode* findInQueue(const QNode* node, int id) {
    if (node == nullptr) {
        return nullptr;
    }
    if (node->data.id == id) {
        return node;
    }
    return findInQueue(node->next, id);
}

// Same for the served stack.
const SNode* findInServed(const SNode* node, int id) {
    if (node == nullptr) {
        return nullptr;
    }
    if (node->data.id == id) {
        return node;
    }
    return findInServed(node->next, id);
}

}  // namespace

int findVisitorById(const DeskState& d, int id, std::ostream& os) {
    const QNode* waiting = findInQueue(d.priority.head, id);
    if (waiting == nullptr) {
        waiting = findInQueue(d.regular.head, id);
    }
    if (waiting != nullptr) {
        os << waiting->data << " - waiting\n";
        return 1;
    }

    if (d.hasCurrent && d.current.id == id) {
        os << d.current << " - at the window\n";
        return 1;
    }

    const SNode* served = findInServed(d.served.top, id);
    if (served != nullptr) {
        os << served->data << " - served\n";
        return 1;
    }

    os << "No visitor with ticket #" << id << ".\n";
    return 0;
}
