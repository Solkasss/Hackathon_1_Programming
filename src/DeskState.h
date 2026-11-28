/*
/  Core desk state: two waiting queues, the stack of served visitors,
/  the visitor at the window, the "3 PRIORITY : 1 REGULAR" streak counter
/  and the next ticket number; plus the enum of possible operation results.
*/

#pragma once
#include "Visitor.h"
#include "LinkedQueue.h"
#include "Stack.h"

// Result codes of core operations. The core does not print error messages itself:
// it returns one of these codes and the UI (console now, possibly GUI later) turns it into text.
enum class Result {
    OK,
    QueuesEmpty,        // F03: nobody is waiting (the current visitor stays at the window)
    NoCurrent,          // F07, F09: nobody is at the window
    NotWaiting,         // F04, F05 (and X1): the ticket is not in any waiting queue
    NameEmpty,          // F01: name is empty after trimming spaces
    NameTooLong,        // F01: longer than 30 characters
    NameBadChars,       // F01: forbidden characters or no letter at all
    DurationOutOfRange, // F07: not in the range 1..240
    NothingToReturn,    // F10: the served stack is empty
    NoDurationData      // F08 (and X1, X3): no recorded duration to average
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

void destroyDesk(DeskState& d); // Frees every node of both queues and the stack, clears the current visitor and resets the streak counter (nextId is kept). Called at program exit; safe to call twice.