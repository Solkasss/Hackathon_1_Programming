#pragma once
#include "Visitor.h"

struct QNode {      // Queue node: stores a visitor and a pointer to the next node in the queue.
    Visitor data;   
    QNode* next = nullptr;
};

struct LinkedQueue {         // Singly linked queue of QNode: keeps the first and last nodes and the number of nodes.
    QNode* head = nullptr;
    QNode* tail = nullptr;
    int size = 0;

    LinkedQueue() = default;
    LinkedQueue(const LinkedQueue&) = delete;            // Copying is forbidden: a shallow copy would share nodes and lead to double delete
    LinkedQueue& operator=(const LinkedQueue&) = delete; // Assignment (b = a) is forbidden for the same reason (and would leak b's old nodes)
};

void pushBack(LinkedQueue& q, const Visitor& v);     // Add a visitor to the back
void pushFront(LinkedQueue& q, const Visitor& v);    // Add a visitor to the front
bool popFront(LinkedQueue& q, Visitor& out);         // Remove the first visitor and copy it to `out`; false if the queue is empty.
bool removeById(LinkedQueue& q, int id);             // Remove the visitor with the given ticket number; false if not found.
bool isEmpty(const LinkedQueue& q);                  // True if the queue is empty
void clear(LinkedQueue& q);                          // Delete all nodes; the queue can be reused afterwards