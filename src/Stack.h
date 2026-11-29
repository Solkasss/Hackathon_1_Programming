#pragma once
#include "Visitor.h"

struct SNode {
    Visitor data;
    SNode* next = nullptr;  
};

struct Stack {
    SNode* top = nullptr;
    int size = 0;

    Stack() = default;
    Stack(const Stack&) = delete;            // Copying is forbidden: a shallow copy would share nodes and lead to double delete
    Stack& operator=(const Stack&) = delete; // Assignment (b = a) is forbidden for the same reason (and would leak b's old nodes)
};

void push(Stack& s, const Visitor& v);   // Push a visitor onto the top
bool pop(Stack& s, Visitor& out);        // Pop the top visitor into `out`; false if the stack is empty
bool isEmpty(const Stack& s);            // True if the stack is empty
void clear(Stack& s);                    // Delete all nodes; the stack can be reused afterwards