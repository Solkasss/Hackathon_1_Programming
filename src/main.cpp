/*
/  Queue Desk console interface: menu 0-10 according to specification QD-SPEC-001.
/  Core operations (Operations, Validation, extra modules) report errors as Result codes;
/  here we turn them into messages (Messages). Only display/search functions write text
/  to the stream they are given.
/
/  Extra tasks from the analogues research, built into existing menu items:
/    X1 item 4 - estimated waiting time          (WaitTime)
/    X2 item 2 - forecast of the call order      (CallForecast)
/    X3 item 8 - statistics per visitor type     (TypeStats)
/    X4 item 6 - search by ticket number too     (FindById)
*/

#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>

#include "CallForecast.h"
#include "FindById.h"
#include "Input.h"
#include "Messages.h"
#include "Operations.h"
#include "TypeStats.h"
#include "Validation.h"
#include "WaitTime.h"

namespace {

const int kForecastLimit = 10;   // how many upcoming calls to show in the forecast

// Thrown when input ends (EOF): the program then exits as cleanly as via item 0.
struct InputClosed {};

std::string ask(const char* prompt) {
    std::cout << prompt;
    std::string line;
    if (!readLine(std::cin, line)) {
        throw InputClosed();
    }
    return line;
}

// Number with one digit after the decimal point: 7.0, 7.5
std::string oneDecimal(double value) {
    std::ostringstream out;
    out << std::fixed << std::setprecision(1) << value;
    return out.str();
}

bool askTicket(int& id) {
    if (!parseInt(ask("Ticket number: "), id)) {
        std::cout << "Ticket number must be a whole number.\n";
        return false;
    }
    return true;
}

void printMenu(const DeskState& d) {
    std::cout << "\n========== Queue Desk ==========\n";
    if (d.hasCurrent) {
        std::cout << "At the window: " << d.current << "\n";
    } else {
        std::cout << "At the window: nobody\n";
    }
    std::cout << "Waiting: " << d.priority.size << " PRIORITY, " << d.regular.size << " REGULAR\n"
              << "--------------------------------\n"
              << " 1. Take ticket\n"
              << " 2. Show queues\n"
              << " 3. Call next\n"
              << " 4. People ahead of ticket\n"
              << " 5. Cancel ticket\n"
              << " 6. Find visitor\n"
              << " 7. Record service duration\n"
              << " 8. Statistics\n"
              << " 9. Postpone current\n"
              << "10. Return last served\n"
              << " 0. Exit\n";
}

// F01. The name is validated first so we don't ask for the type when the name is already invalid.
void menuTakeTicket(DeskState& d) {
    std::string name = ask("Visitor name (Latin letters): ");
    std::string check = name;
    const Result nameCheck = validateName(check);
    if (nameCheck != Result::OK) {
        std::cout << resultMessage(nameCheck) << "\n";
        return;
    }

    int choice = 0;
    if (!parseInt(ask("Type (1 - REGULAR, 2 - PRIORITY): "), choice) || (choice != 1 && choice != 2)) {
        std::cout << "Invalid type: enter 1 or 2. Ticket was not issued.\n";
        return;
    }
    const VisitorType type = (choice == 2) ? VisitorType::PRIORITY : VisitorType::REGULAR;

    Visitor v;
    const Result r = registerVisitor(d, name, type, v);
    if (r != Result::OK) {
        std::cout << resultMessage(r) << "\n";
        return;
    }
    std::cout << "Ticket issued: " << v << "\n";
}

// F02 + X2 (forecast of the call order).
void menuShowQueues(const DeskState& d) {
    showQueues(d, std::cout);
    const int waiting = d.priority.size + d.regular.size;
    if (waiting == 0) {
        return;
    }
    std::cout << "Next calls: ";
    const int shown = forecastCalls(d, kForecastLimit, std::cout);
    if (shown < waiting) {
        std::cout << ", ...";
    }
    std::cout << "\n";
}

// F03. If someone was at the window, they are closed automatically without a duration.
void menuCallNext(DeskState& d) {
    const bool hadCurrent = d.hasCurrent;
    const Visitor previous = d.current;

    Visitor v;
    const Result r = callNext(d, v);
    if (r != Result::OK) {
        std::cout << resultMessage(r) << "\n";
        if (d.hasCurrent) {
            std::cout << "Still at the window: " << d.current << "\n";
        }
        return;
    }
    if (hadCurrent) {
        std::cout << "Closed without duration: " << previous << "\n";
    }
    std::cout << "Now at the window: " << v << "\n";
}

// F04 + X1 (estimated waiting time).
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
    std::cout << "People ahead of #" << id << ": " << ahead << "\n";
    if (r == Result::OK) {
        std::cout << "Estimated wait: ~" << oneDecimal(minutes) << " min\n";
    } else {
        std::cout << "Estimated wait: unknown (no service durations recorded yet)\n";
    }
}

// F05.
void menuCancel(DeskState& d) {
    int id = 0;
    if (!askTicket(id)) {
        return;
    }
    const Result r = cancelTicket(d, id);
    if (r == Result::OK) {
        std::cout << "Ticket #" << id << " cancelled.\n";
    } else {
        std::cout << resultMessage(r) << "\n";
    }
}

// F06 + X4. Names cannot contain digits, so an all-digit string is a ticket number.
void menuFind(const DeskState& d) {
    const std::string query = trimSpaces(ask("Name (or part of it) or ticket number: "));
    if (query.empty()) {
        std::cout << "Search text cannot be empty.\n";
        return;
    }
    if (isAllDigits(query)) {
        int id = 0;
        if (!parseInt(query, id)) {
            std::cout << "Ticket number is too large.\n";
            return;
        }
        findVisitorById(d, id, std::cout);
        return;
    }
    findVisitors(d, query, std::cout);
}

// F07. Check for a current visitor first so we don't ask for the duration needlessly.
void menuRecordDuration(DeskState& d) {
    if (!d.hasCurrent) {
        std::cout << resultMessage(Result::NoCurrent) << "\n";
        return;
    }
    int minutes = 0;
    if (!parseInt(ask("Service duration in minutes (1-240): "), minutes)) {
        std::cout << resultMessage(Result::DurationOutOfRange) << "\n";
        return;
    }
    const Visitor who = d.current;
    const Result r = recordDuration(d, minutes);
    if (r != Result::OK) {
        std::cout << resultMessage(r) << "\n";
        return;
    }
    std::cout << "Recorded " << minutes << " min for " << who << ". Window is free.\n";
}

void printTypeLine(const DeskState& d, VisitorType type) {
    int served = 0;
    double avg = 0.0;
    const Result r = getTypeStats(d, type, served, avg);
    std::cout << "  " << typeToStr(type) << ": served " << served << ", average ";
    if (r == Result::OK) {
        std::cout << oneDecimal(avg) << " min\n";
    } else {
        std::cout << "no data\n";
    }
}

// F08 + X3 (per visitor type).
void menuStats(const DeskState& d) {
    int served = 0;
    int waiting = 0;
    double avg = 0.0;
    const Result r = getStats(d, served, waiting, avg);
    std::cout << "Served: " << served << "\n"
              << "Waiting: " << waiting << "\n"
              << "Average duration: ";
    if (r == Result::OK) {
        std::cout << oneDecimal(avg) << " min\n";
    } else {
        std::cout << resultMessage(r) << "\n";
    }
    std::cout << "By type:\n";
    printTypeLine(d, VisitorType::PRIORITY);
    printTypeLine(d, VisitorType::REGULAR);
}

// F09.
void menuPostpone(DeskState& d) {
    Visitor v;
    const Result r = postponeCurrent(d, v);
    if (r != Result::OK) {
        std::cout << resultMessage(r) << "\n";
        return;
    }
    std::cout << "Postponed to the end of " << typeToStr(v.type) << " queue: " << v << "\n";
}

// F10.
void menuReturn(DeskState& d) {
    Visitor v;
    const Result r = returnLastServed(d, v);
    if (r != Result::OK) {
        std::cout << resultMessage(r) << "\n";
        return;
    }
    std::cout << "Returned to the front of " << typeToStr(v.type) << " queue: " << v << "\n";
}

// Returns false when the program should exit (item 0).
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
        default: std::cout << "No such menu item: choose 0-10.\n"; break;
    }
    return true;
}

}  // namespace

int main() {
    DeskState desk;
    try {
        bool running = true;
        while (running) {
            printMenu(desk);
            int choice = -1;
            if (!parseInt(ask("Choose: "), choice)) {
                std::cout << "Enter a menu number 0-10.\n";
                continue;
            }
            running = handleChoice(desk, choice);
        }
    } catch (const InputClosed&) {
        std::cout << "\nInput closed.\n";
    }

    destroyDesk(desk);   // free all nodes of both queues and the stack
    std::cout << "Goodbye!\n";
    return 0;
}
