#include "TypeStats.h"

namespace {

// Recursively walks the stack from top to bottom and accumulates the counters for one type.
void collect(const SNode* node, VisitorType type,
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
    collect(node->next, type, served, withDuration, total);
}

}  // namespace

Result getTypeStats(const DeskState& d, VisitorType type, int& served, double& avg) {
    int count = 0;
    int withDuration = 0;
    long long total = 0;
    collect(d.served.top, type, count, withDuration, total);

    served = count;
    if (withDuration == 0) {
        avg = 0.0;
        return Result::NoDurationData;
    }
    avg = static_cast<double>(total) / withDuration;
    return Result::OK;
}
