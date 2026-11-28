#include "Input.h"

#include <climits>

namespace {

bool isSpaceChar(char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

bool isDigitChar(char c) {
    return c >= '0' && c <= '9';
}

}  // namespace

// getline is safe by itself: unlike cin >> x it leaves no leftovers in the buffer.
// A trailing '\r' is removed so input with Windows line endings works too.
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

// Manual parsing instead of std::stoi: stoi throws exceptions and accepts "12abc" as 12.
// Only [whitespace][+|-]digits[whitespace] within the int range is accepted here.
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
        return false;                                   // sign only, no digits
    }

    long long value = 0;
    const long long limit = negative ? -static_cast<long long>(INT_MIN) : INT_MAX;
    for (; i < s.size(); ++i) {
        if (!isDigitChar(s[i])) {
            return false;                               // dot, comma, letters, etc.
        }
        value = value * 10 + (s[i] - '0');
        if (value > limit) {
            return false;                               // int overflow
        }
    }

    out = static_cast<int>(negative ? -value : value);
    return true;
}
