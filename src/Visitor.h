#pragma once
#include <string>
#include <ostream>

enum class VisitorType {
    REGULAR,
    PRIORITY
};

struct Visitor {
    int id = 0;                                 // Ticket number
    std::string name;                                // Visitor name
    VisitorType type = VisitorType::REGULAR;    // Type (REGULAR or PRIORITY)
    bool hasDuration = false;                   // False if no duration was recorded; such a visitor is excluded from the average duration
    int duration = 0;                           // Service duration in minutes (1-240), valid only if hasDuration
};

std::string typeToStr(VisitorType user); // Convert a VisitorType to "REGULAR" / "PRIORITY"

std::ostream& operator<<(std::ostream& os, const Visitor& user); // Print a visitor as "#<id> <name> (<TYPE>)"