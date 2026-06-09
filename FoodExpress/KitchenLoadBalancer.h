#pragma once
#include "Order.h"
#include <vector>
#include <string>
#include <iostream>
#include <iomanip>
#include <stdexcept>

// Custom Circular Queue for each kitchen slot
// Justification: O(1) enqueue/dequeue, fixed capacity per restaurant, cache-friendly
struct CircularQueue {
    std::vector<Order> buffer;
    int front, rear, count, capacity;

    CircularQueue(int cap = 20) : buffer(cap), front(0), rear(0), count(0), capacity(cap) {}

    bool enqueue(const Order& o) {
        if (count == capacity) return false; // Kitchen full
        buffer[rear] = o;
        rear = (rear + 1) % capacity;
        count++;
        return true;
    }

    Order dequeue() {
        if (count == 0) throw std::runtime_error("Queue empty");
        Order o = buffer[front];
        front = (front + 1) % capacity;
        count--;
        return o;
    }

    Order peek() const {
        if (count == 0) throw std::runtime_error("Queue empty");
        return buffer[front];
    }

    bool isEmpty() const { return count == 0; }
    bool isFull() const { return count == capacity; }
    int size() const { return count; }
    float loadFactor() const { return (float)count / capacity; }
};

struct Restaurant {
    int id;
    std::string name;
    int maxCapacity;
    CircularQueue kitchen;
    int totalProcessed;
    int totalWaitTime;

    Restaurant(int id, const std::string& name, int cap = 10)
        : id(id), name(name), maxCapacity(cap), kitchen(cap), totalProcessed(0), totalWaitTime(0) {}

    // Estimate waiting time based on current load and average prep time
    int estimateWaitTime() const {
        if (kitchen.isEmpty()) return 0;
        int total = 0;
        // Approximate: average of queued prep times
        // We traverse snapshot-style
        CircularQueue tmp = kitchen;
        while (!tmp.isEmpty()) {
            total += tmp.dequeue().prepTime;
        }
        return total;
    }

    float loadFactor() const { return kitchen.loadFactor(); }
};

// Kitchen Load Balancer using Round-Robin + Overflow Redistribution
// Justification: O(1) assignment per order, O(k) rebalance where k = # restaurants
class KitchenLoadBalancer {
private:
    std::vector<Restaurant> restaurants;
    int roundRobinIdx;

    // Find least loaded restaurant — O(k)
    int findLeastLoaded() const {
        int best = 0;
        float bestLoad = restaurants[0].loadFactor();
        for (int i = 1; i < (int)restaurants.size(); i++) {
            if (restaurants[i].loadFactor() < bestLoad) {
                bestLoad = restaurants[i].loadFactor();
                best = i;
            }
        }
        return best;
    }

public:
    KitchenLoadBalancer() : roundRobinIdx(0) {}

    void addRestaurant(int id, const std::string& name, int capacity = 10) {
        restaurants.emplace_back(id, name, capacity);
    }

    int restaurantCount() const { return restaurants.size(); }

    // Assign order to its restaurant; if overloaded, reroute to least loaded — O(k)
    bool assignOrder(Order& order) {
        // Find restaurant by id
        int target = -1;
        for (int i = 0; i < (int)restaurants.size(); i++) {
            if (restaurants[i].id == order.restaurantId) { target = i; break; }
        }

        if (target == -1) {
            std::cout << "[Kitchen] Restaurant not found for order #" << order.id << "\n";
            return false;
        }

        if (restaurants[target].loadFactor() >= 0.85f) {
            // Overloaded — rebalance to least loaded
            int alt = findLeastLoaded();
            if (alt == target) {
                std::cout << "[Kitchen] All kitchens heavily loaded! Order #" << order.id << " queued anyway.\n";
                // Force queue it
                restaurants[target].kitchen.enqueue(order);
                return true;
            }
            std::cout << "[Kitchen] Restaurant '" << restaurants[target].name
                      << "' overloaded (" << (int)(restaurants[target].loadFactor()*100) << "%). "
                      << "Redirecting order #" << order.id << " to '" << restaurants[alt].name << "'.\n";
            order.restaurantName = restaurants[alt].name;
            order.restaurantId   = restaurants[alt].id;
            target = alt;
        }

        bool ok = restaurants[target].kitchen.enqueue(order);
        if (ok) {
            std::cout << "[Kitchen] Order #" << order.id << " queued at '" << restaurants[target].name
                      << "'. Load: " << (int)(restaurants[target].loadFactor()*100) << "%"
                      << " | Est. wait: " << restaurants[target].estimateWaitTime() << " min\n";
        }
        return ok;
    }

    // Complete next order from a restaurant — O(1)
    bool completeNext(int restaurantId) {
        for (auto& r : restaurants) {
            if (r.id == restaurantId && !r.kitchen.isEmpty()) {
                Order done = r.kitchen.dequeue();
                r.totalProcessed++;
                std::cout << "[Kitchen] Order #" << done.id << " completed at '" << r.name << "'.\n";
                return true;
            }
        }
        return false;
    }

    // Dynamic rebalancing: move orders from overloaded to underloaded — O(k * n)
    void rebalance() {
        if (restaurants.size() < 2) return;
        bool moved = false;
        for (int i = 0; i < (int)restaurants.size(); i++) {
            if (restaurants[i].loadFactor() > 0.8f) {
                int target = findLeastLoaded();
                if (target == i) continue;
                if (restaurants[target].loadFactor() < 0.5f && !restaurants[i].kitchen.isEmpty()) {
                    Order o = restaurants[i].kitchen.dequeue();
                    o.restaurantId = restaurants[target].id;
                    o.restaurantName = restaurants[target].name;
                    restaurants[target].kitchen.enqueue(o);
                    std::cout << "[Kitchen] Rebalanced: Order #" << o.id
                              << " moved from '" << restaurants[i].name
                              << "' to '" << restaurants[target].name << "'\n";
                    moved = true;
                }
            }
        }
        if (!moved) std::cout << "[Kitchen] No rebalancing needed.\n";
    }

    void displayStatus() const {
        std::cout << "\n" << std::string(60, '=') << "\n";
        std::cout << " KITCHEN LOAD STATUS\n";
        std::cout << std::string(60, '=') << "\n";
        std::cout << std::left
                  << std::setw(5)  << "ID"
                  << std::setw(20) << "Restaurant"
                  << std::setw(10) << "Queued"
                  << std::setw(10) << "Capacity"
                  << std::setw(10) << "Load%"
                  << std::setw(12) << "Est.Wait"
                  << std::setw(10) << "Processed" << "\n";
        std::cout << std::string(77, '-') << "\n";
        for (const auto& r : restaurants) {
            std::string bar = "[";
            int filled = (int)(r.loadFactor() * 10);
            for (int i = 0; i < 10; i++) bar += (i < filled ? "█" : "░");
            bar += "]";
            std::cout << std::left
                      << std::setw(5)  << r.id
                      << std::setw(20) << r.name.substr(0,19)
                      << std::setw(10) << r.kitchen.size()
                      << std::setw(10) << r.maxCapacity
                      << std::setw(10) << (int)(r.loadFactor()*100)
                      << std::setw(12) << r.estimateWaitTime()
                      << std::setw(10) << r.totalProcessed << "\n";
        }
    }

    std::vector<Restaurant>& getRestaurants() { return restaurants; }
    Restaurant* getRestaurantById(int id) {
        for (auto& r : restaurants) if (r.id == id) return &r;
        return nullptr;
    }

    // Returns {restaurantId, orderId} pairs for all queued orders (for persistence)
    std::vector<std::pair<int,int>> getKitchenSnapshot() const {
        std::vector<std::pair<int,int>> snapshot;
        for (const auto& r : restaurants) {
            CircularQueue tmp = r.kitchen;
            while (!tmp.isEmpty()) {
                Order o = tmp.dequeue();
                snapshot.push_back({r.id, o.id});
            }
        }
        return snapshot;
    }

    // Re-enqueue an order into the correct restaurant kitchen (used on load)
    bool reEnqueue(int restaurantId, const Order& o) {
        for (auto& r : restaurants) {
            if (r.id == restaurantId) return r.kitchen.enqueue(o);
        }
        return false;
    }
};
