#include "WaitTime.h"
#include "Operations.h"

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
