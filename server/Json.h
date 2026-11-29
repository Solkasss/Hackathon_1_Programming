/*
/  Minimal JSON support for the HTTP API (no extra dependency).
/  Writer: appends JSON tokens to a std::string.
/  Reader: parses only a flat request object {"key": string|number|true|false|null, ...}.
/  Like the core, no STL containers are used: fields live in a fixed-size array.
*/

#pragma once
#include <string>

#include "DeskState.h"

// ---------- Writer ----------
void jsonString(std::string& out, const std::string& text);   // "text" with escaping
void jsonNumber(std::string& out, double value);              // finite double, null otherwise
void jsonVisitor(std::string& out, const Visitor& v);         // {"id","name","type","hasDuration","duration"}
const char* resultCode(Result r);                             // "OK", "QueuesEmpty", ... (stable machine-readable code)

// ---------- Reader ----------
enum class JsonKind { String, Number, Bool, Null };

struct JsonField {
    std::string key;
    JsonKind kind = JsonKind::Null;
    std::string text;    // decoded string, or the raw number token
    bool flag = false;   // value for Bool
};

const int JSON_MAX_FIELDS = 8;

struct JsonObject {
    JsonField fields[JSON_MAX_FIELDS];
    int count = 0;
};

// Parses `body` into `out`. Empty/whitespace-only body yields an empty object.
// Returns false for anything else than a flat object (nested values, syntax errors, too many fields).
bool parseFlatObject(const std::string& body, JsonObject& out);

// Returns the field with this key or nullptr.
const JsonField* findField(const JsonObject& obj, const char* key);
