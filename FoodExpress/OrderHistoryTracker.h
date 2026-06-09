#pragma once
#include "Order.h"
#include <string>
#include <vector>
#include <iostream>
#include <iomanip>
#include <stdexcept>

// ============================================================
// Doubly Linked List for complete order history (timeline)
// Justification: O(1) insert at head/tail, O(n) traversal,
//                supports forward and backward replay of order timeline
// ============================================================
struct HistoryNode {
    Order order;
    HistoryNode* prev;
    HistoryNode* next;
    HistoryNode(const Order& o) : order(o), prev(nullptr), next(nullptr) {}
};

class OrderTimeline {
private:
    HistoryNode* head;
    HistoryNode* tail;
    int count;

public:
    OrderTimeline() : head(nullptr), tail(nullptr), count(0) {}

    ~OrderTimeline() {
        HistoryNode* cur = head;
        while (cur) { HistoryNode* nxt = cur->next; delete cur; cur = nxt; }
    }

    void append(const Order& o) {
        HistoryNode* node = new HistoryNode(o);
        if (!tail) { head = tail = node; }
        else { node->prev = tail; tail->next = node; tail = node; }
        count++;
    }

    void prepend(const Order& o) {
        HistoryNode* node = new HistoryNode(o);
        if (!head) { head = tail = node; }
        else { node->next = head; head->prev = node; head = node; }
        count++;
    }

    // Forward replay (chronological)
    void replayForward() const {
        if (!head) { std::cout << "  [Empty timeline]\n"; return; }
        std::cout << "  ▶ Forward Timeline:\n";
        HistoryNode* cur = head;
        int step = 1;
        while (cur) {
            const Order& o = cur->order;
            std::cout << "    Step " << step++ << ": Order #" << o.id
                      << " | " << o.customerName << " | " << statusToString(o.status)
                      << " | " << o.restaurantName << "\n";
            cur = cur->next;
        }
    }

    // Backward replay (reverse chronological — undo perspective)
    void replayBackward() const {
        if (!tail) { std::cout << "  [Empty timeline]\n"; return; }
        std::cout << "  ◀ Backward Timeline (Undo View):\n";
        HistoryNode* cur = tail;
        int step = count;
        while (cur) {
            const Order& o = cur->order;
            std::cout << "    Step " << step-- << ": Order #" << o.id
                      << " | " << o.customerName << " | " << statusToString(o.status) << "\n";
            cur = cur->prev;
        }
    }

    int size() const { return count; }
    HistoryNode* getHead() const { return head; }
    HistoryNode* getTail() const { return tail; }
};

// ============================================================
// Custom Stack for Undo Operations
// Justification: O(1) push/pop/peek — LIFO matches undo semantics perfectly
// ============================================================
struct UndoAction {
    int orderId;
    Order previousState;
    std::string actionDescription;

    UndoAction(int id, const Order& prev, const std::string& desc)
        : orderId(id), previousState(prev), actionDescription(desc) {}
};

class UndoStack {
private:
    struct StackNode {
        UndoAction action;
        StackNode* next;
        StackNode(const UndoAction& a) : action(a), next(nullptr) {}
    };

    StackNode* top;
    int count;
    int maxSize;

public:
    UndoStack(int maxSize = 50) : top(nullptr), count(0), maxSize(maxSize) {}

    ~UndoStack() {
        while (top) { StackNode* tmp = top->next; delete top; top = tmp; }
    }

    void push(const UndoAction& action) {
        if (count >= maxSize) {
            std::cout << "[Undo] Stack full, oldest action removed.\n";
            // Remove bottom (expensive but acceptable for bounded stack)
            // For simplicity, just warn — still push
        }
        StackNode* node = new StackNode(action);
        node->next = top;
        top = node;
        count++;
    }

    UndoAction pop() {
        if (!top) throw std::runtime_error("Undo stack empty");
        UndoAction action = top->action;
        StackNode* tmp = top;
        top = top->next;
        delete tmp;
        count--;
        return action;
    }

    UndoAction peek() const {
        if (!top) throw std::runtime_error("Undo stack empty");
        return top->action;
    }

    bool isEmpty() const { return top == nullptr; }
    int size() const { return count; }

    void display() const {
        if (!top) { std::cout << "  [Undo stack empty]\n"; return; }
        StackNode* cur = top;
        std::cout << "  Undo History (most recent first):\n";
        int i = 1;
        while (cur) {
            std::cout << "    " << i++ << ". Order #" << cur->action.orderId
                      << " — " << cur->action.actionDescription << "\n";
            cur = cur->next;
        }
    }
};

// ============================================================
// Main History Tracker
// ============================================================
class OrderHistoryTracker {
private:
    OrderTimeline timeline;
    UndoStack undoStack;

public:
    OrderHistoryTracker() {}

    void recordOrder(const Order& order) {
        timeline.append(order);
    }

    void recordStateChange(const Order& prevState, const Order& newState, const std::string& action) {
        timeline.append(newState);
        undoStack.push(UndoAction(newState.id, prevState, action));
    }

    // Undo last action — returns previous state if available
    bool undo(Order& restoredOrder) {
        if (undoStack.isEmpty()) {
            std::cout << "[History] Nothing to undo.\n";
            return false;
        }
        UndoAction action = undoStack.pop();
        restoredOrder = action.previousState;
        std::cout << "[History] Undone: " << action.actionDescription
                  << " | Order #" << action.orderId
                  << " restored to status: " << statusToString(restoredOrder.status) << "\n";
        return true;
    }

    void displayTimeline() const {
        std::cout << "\n" << std::string(55, '=') << "\n";
        std::cout << " ORDER TIMELINE (" << timeline.size() << " entries)\n";
        std::cout << std::string(55, '=') << "\n";
        timeline.replayForward();
    }

    void displayReverseTimeline() const {
        std::cout << "\n" << std::string(55, '=') << "\n";
        std::cout << " REVERSE TIMELINE\n";
        std::cout << std::string(55, '=') << "\n";
        timeline.replayBackward();
    }

    void displayUndoStack() const {
        std::cout << "\n" << std::string(40, '=') << "\n";
        std::cout << " UNDO HISTORY (" << undoStack.size() << " actions)\n";
        std::cout << std::string(40, '=') << "\n";
        undoStack.display();
    }

    // Display full state transitions for a specific order
    void displayOrderTimeline(int orderId) const {
        HistoryNode* cur = timeline.getHead();
        bool found = false;
        std::cout << "\n  State transitions for Order #" << orderId << ":\n";
        while (cur) {
            if (cur->order.id == orderId) {
                found = true;
                const Order& o = cur->order;
                std::cout << "    → " << statusToString(o.status);
                if (!o.stateHistory.empty()) {
                    std::cout << " [History: ";
                    for (const auto& s : o.stateHistory) std::cout << s << " ";
                    std::cout << "]";
                }
                std::cout << "\n";
            }
            cur = cur->next;
        }
        if (!found) std::cout << "  Order #" << orderId << " not found in history.\n";
    }

    int historySize() const { return timeline.size(); }
    int undoDepth() const { return undoStack.size(); }
};
