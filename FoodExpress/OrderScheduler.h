#pragma once
#include "Order.h"
#include <vector>
#include <stdexcept>
#include <iostream>
#include <iomanip>

// Custom Max-Heap Priority Queue
// Priority = lower numeric priority value + customer category boost + deadline urgency
// Justification: O(log n) insert/delete, O(1) peek — ideal for real-time scheduling
// Space: O(n)
class OrderScheduler {
private:
    struct HeapNode {
        Order order;
        int effectivePriority; // computed key for heap

        HeapNode(const Order& o) : order(o) {
            // Lower numeric priority = higher effective priority
            // VIP gets +30 boost, PREMIUM +15, REGULAR +0
            // Deadline urgency: closer deadline = higher priority
            int categoryBoost = 0;
            if (o.category == CustomerCategory::VIP)     categoryBoost = 30;
            else if (o.category == CustomerCategory::PREMIUM) categoryBoost = 15;

            int deadlineUrgency = 0;
            if (o.deadline <= 10) deadlineUrgency = 20;
            else if (o.deadline <= 20) deadlineUrgency = 10;

            // Effective priority: higher = served first
            effectivePriority = (10 - o.priority) * 5 + categoryBoost + deadlineUrgency;
        }
    };

    std::vector<HeapNode> heap;
    int currentTime;

    int parent(int i) { return (i - 1) / 2; }
    int leftChild(int i) { return 2 * i + 1; }
    int rightChild(int i) { return 2 * i + 2; }

    void heapifyUp(int i) {
        while (i > 0 && heap[i].effectivePriority > heap[parent(i)].effectivePriority) {
            std::swap(heap[i], heap[parent(i)]);
            i = parent(i);
        }
    }

    void heapifyDown(int i) {
        int size = heap.size();
        int largest = i;
        int l = leftChild(i), r = rightChild(i);
        if (l < size && heap[l].effectivePriority > heap[largest].effectivePriority) largest = l;
        if (r < size && heap[r].effectivePriority > heap[largest].effectivePriority) largest = r;
        if (largest != i) {
            std::swap(heap[i], heap[largest]);
            heapifyDown(largest);
        }
    }

    int findById(int orderId) {
        for (int i = 0; i < (int)heap.size(); i++)
            if (heap[i].order.id == orderId) return i;
        return -1;
    }

public:
    OrderScheduler() : currentTime(0) {}

    // O(log n) insertion
    void insertOrder(const Order& order) {
        heap.emplace_back(order);
        heapifyUp(heap.size() - 1);
        std::cout << "[Scheduler] Order #" << order.id << " inserted. Effective priority: "
                  << heap.back().effectivePriority << "\n";
    }

    // O(1) peek at highest priority order
    Order peekNext() const {
        if (heap.empty()) throw std::runtime_error("Scheduler is empty");
        return heap[0].order;
    }

    // O(log n) extract highest priority
    Order extractNext() {
        if (heap.empty()) throw std::runtime_error("Scheduler is empty");
        Order top = heap[0].order;
        heap[0] = heap.back();
        heap.pop_back();
        if (!heap.empty()) heapifyDown(0);
        return top;
    }

    // O(n) cancel order - find + remove
    bool cancelOrder(int orderId) {
        int idx = findById(orderId);
        if (idx == -1) return false;
        heap[idx] = heap.back();
        heap.pop_back();
        if (idx < (int)heap.size()) {
            heapifyUp(idx);
            heapifyDown(idx);
        }
        return true;
    }

    // O(n + log n) update priority
    bool updatePriority(int orderId, int newPriority) {
        int idx = findById(orderId);
        if (idx == -1) return false;
        heap[idx].order.priority = newPriority;
        // Recompute effective priority
        HeapNode updated(heap[idx].order);
        heap[idx] = updated;
        heapifyUp(idx);
        heapifyDown(idx);
        return true;
    }

    // Mark delayed orders (deadline passed)
    void checkAndMarkDelayed(int currentTime) {
        for (auto& node : heap) {
            if (node.order.deadline <= currentTime && node.order.status != OrderStatus::DELAYED) {
                node.order.status = OrderStatus::DELAYED;
                std::cout << "[Scheduler] Order #" << node.order.id << " marked DELAYED!\n";
            }
        }
    }

    // Dynamic rescheduling — boost priority of delayed orders
    void rescheduleDelayed() {
        bool changed = false;
        for (auto& node : heap) {
            if (node.order.status == OrderStatus::DELAYED) {
                node.order.priority = std::max(1, node.order.priority - 2);
                HeapNode updated(node.order);
                node = updated;
                changed = true;
            }
        }
        if (changed) {
            // Rebuild heap — O(n)
            for (int i = heap.size() / 2 - 1; i >= 0; i--)
                heapifyDown(i);
            std::cout << "[Scheduler] Delayed orders rescheduled with boosted priority.\n";
        }
    }

    bool isEmpty() const { return heap.empty(); }
    int size() const { return heap.size(); }
    void setCurrentTime(int t) { currentTime = t; }

    // Returns all orders currently in the heap (for persistence)
    std::vector<Order> getAllOrders() const {
        std::vector<Order> result;
        for (const auto& node : heap) result.push_back(node.order);
        return result;
    }

    // Returns just the IDs of pending orders (lightweight snapshot)
    std::vector<int> getAllIds() const {
        std::vector<int> ids;
        for (const auto& node : heap) ids.push_back(node.order.id);
        return ids;
    }

    void displayAll() const {
        if (heap.empty()) { std::cout << "  [No orders in scheduler]\n"; return; }
        std::cout << std::left
                  << std::setw(6)  << "ID"
                  << std::setw(15) << "Customer"
                  << std::setw(18) << "Restaurant"
                  << std::setw(10) << "Category"
                  << std::setw(9)  << "Priority"
                  << std::setw(9)  << "Deadline"
                  << std::setw(12) << "Status"
                  << std::setw(10) << "EffPri" << "\n";
        std::cout << std::string(89, '-') << "\n";
        for (const auto& node : heap) {
            const Order& o = node.order;
            std::cout << std::left
                      << std::setw(6)  << o.id
                      << std::setw(15) << o.customerName.substr(0,14)
                      << std::setw(18) << o.restaurantName.substr(0,17)
                      << std::setw(10) << categoryToString(o.category)
                      << std::setw(9)  << o.priority
                      << std::setw(9)  << o.deadline
                      << std::setw(12) << statusToString(o.status)
                      << std::setw(10) << node.effectivePriority << "\n";
        }
    }
};
