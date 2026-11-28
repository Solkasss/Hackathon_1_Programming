#include "Validation.h"

// Character helpers without <cctype>: we work with ASCII only,
// so Cyrillic bytes and other non-ASCII characters are rejected automatically.
namespace {

bool isLatinLetter(char c)
{
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

bool isAllowedNameChar(char c)
{
    return isLatinLetter(c) || c == ' ' || c == '-' || c == '\'';
}

}  // namespace

// Trims spaces at both ends (the name is modified in place) and checks the spec rules:
// 1-30 characters, only A-Z, a-z, space, '-', '\'', at least one letter.
Result validateName(std::string& name)
{
    std::string::size_type begin = 0;
    std::string::size_type end = name.size();
    while (begin < end && name[begin] == ' ')
    {
        ++begin;
    }
    while (end > begin && name[end - 1] == ' ')
    {
        --end;
    }
    name = name.substr(begin, end - begin);

    if (name.empty())
    {
        return Result::NameEmpty;
    }
    if (name.size() > 30)
    {
        return Result::NameTooLong;
    }

    bool hasLetter = false;
    for (std::string::size_type i = 0; i < name.size(); ++i)
    {
        if (!isAllowedNameChar(name[i]))
        {
            return Result::NameBadChars;
        }
        if (isLatinLetter(name[i]))
        {
            hasLetter = true;
        }
    }
    if (!hasLetter)
    {
        return Result::NameBadChars;
    }
    return Result::OK;
}

// Service duration is a whole number of minutes from 1 to 240.
Result validateDuration(int time)
{
    if (time < 1 || time > 240)
    {
        return Result::DurationOutOfRange;
    }
    return Result::OK;
}
