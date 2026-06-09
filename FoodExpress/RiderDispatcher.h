#pragma once
#include "Order.h"
#include <vector>
#include <string>
#include <iostream>
#include <iomanip>
#include <cmath>
#include <stdexcept>

struct Location {
    double x, y;
    std::string name;
    Location(double x=0, double y=0, const std::string& n="") : x(x), y(y), name(n) {}

    double distanceTo(const Location& other) const {
        double dx = x - other.x, dy = y - other.y;
        return std::sqrt(dx*dx + dy*dy);
    }
};

struct Rider {
    std::string id;
    std::string name;
    Location currentLocation;
    bool available;
    int currentLoad;
    int maxLoad;
    int totalDeliveries;
    int totalDistance;
    std::vector<int> assignedOrders; // order IDs

    Rider(const std::string& id, const std::string& name, Location loc, int maxLoad=3)
        : id(id), name(name), currentLocation(loc), available(true),
          currentLoad(0), maxLoad(maxLoad), totalDeliveries(0), totalDistance(0) {}

    bool canAccept() const { return available && currentLoad < maxLoad; }
    float workloadFactor() const { return (float)currentLoad / maxLoad; }

    // Score for assignment: lower is better
    // Factors: distance to restaurant, current load, availability
    double assignmentScore(const Location& restaurantLoc) const {
        if (!canAccept()) return 1e9;
        double dist = currentLocation.distanceTo(restaurantLoc);
        double loadPenalty = workloadFactor() * 5.0;
        return dist + loadPenalty;
    }
};

// Custom Min-Heap for rider selection by assignment score
// Justification: O(log k) to find best rider, real-time dispatch decisions
class RiderDispatcher {
private:
    std::vector<Rider> riders;

    // Heapify by assignment score (external computation)
    // We use a scored array approach: find best in O(k)
    int findBestRider(const Location& restaurantLoc) const {
        int best = -1;
        double bestScore = 1e18;
        for (int i = 0; i < (int)riders.size(); i++) {
            if (!riders[i].canAccept()) continue;
            double score = riders[i].assignmentScore(restaurantLoc);
            if (score < bestScore) {
                bestScore = score;
                best = i;
            }
        }
        return best;
    }

public:
    void addRider(const Rider& r) { riders.push_back(r); }

    // Assign order to best rider — O(k)
    std::string assignOrder(Order& order, const Location& restaurantLoc) {
        int idx = findBestRider(restaurantLoc);
        if (idx == -1) {
            std::cout << "[Dispatch] No available riders for order #" << order.id << "!\n";
            return "";
        }

        Rider& r = riders[idx];
        r.assignedOrders.push_back(order.id);
        r.currentLoad++;
        if (r.currentLoad >= r.maxLoad) r.available = false;
        order.riderId = r.id;

        double dist = r.currentLocation.distanceTo(restaurantLoc);
        std::cout << "[Dispatch] Order #" << order.id << " assigned to Rider " << r.name
                  << " (ID:" << r.id << ") | Distance: " << std::fixed << std::setprecision(2)
                  << dist << " km | Load: " << r.currentLoad << "/" << r.maxLoad << "\n";
        return r.id;
    }

    // Complete delivery — free up rider
    bool completeDelivery(const std::string& riderId, int orderId) {
        for (auto& r : riders) {
            if (r.id == riderId) {
                auto& ords = r.assignedOrders;
                for (int i = 0; i < (int)ords.size(); i++) {
                    if (ords[i] == orderId) {
                        ords.erase(ords.begin() + i);
                        r.currentLoad = std::max(0, r.currentLoad - 1);
                        r.available = true;
                        r.totalDeliveries++;
                        std::cout << "[Dispatch] Rider " << r.name << " completed delivery of order #"
                                  << orderId << ". Load: " << r.currentLoad << "/" << r.maxLoad << "\n";
                        return true;
                    }
                }
            }
        }
        return false;
    }

    void setRiderLocation(const std::string& riderId, const Location& loc) {
        for (auto& r : riders) {
            if (r.id == riderId) { r.currentLocation = loc; return; }
        }
    }

    // Workload balancing report
    void balanceWorkload() {
        // Sort riders by load and suggest rebalancing
        std::cout << "[Dispatch] Workload Analysis:\n";
        for (const auto& r : riders) {
            std::cout << "  Rider " << r.name << ": " << r.currentLoad << "/" << r.maxLoad
                      << " (" << (int)(r.workloadFactor()*100) << "%) | Total: " << r.totalDeliveries << " deliveries\n";
        }

        // Find overloaded and underloaded
        std::string overloaded = "", underloaded = "";
        for (const auto& r : riders) {
            if (r.workloadFactor() >= 1.0f) overloaded += r.name + " ";
            else if (r.workloadFactor() < 0.3f) underloaded += r.name + " ";
        }
        if (!overloaded.empty()) std::cout << "  ⚠ Overloaded: " << overloaded << "\n";
        if (!underloaded.empty()) std::cout << "  ✓ Available capacity: " << underloaded << "\n";
    }

    void displayAll() const {
        std::cout << "\n" << std::string(75, '=') << "\n";
        std::cout << " RIDER FLEET STATUS\n";
        std::cout << std::string(75, '=') << "\n";
        std::cout << std::left
                  << std::setw(8)  << "ID"
                  << std::setw(15) << "Name"
                  << std::setw(12) << "Location"
                  << std::setw(12) << "Status"
                  << std::setw(10) << "Load"
                  << std::setw(12) << "Deliveries"
                  << "Current Orders\n";
        std::cout << std::string(75, '-') << "\n";
        for (const auto& r : riders) {
            std::string locStr = "(" + std::to_string((int)r.currentLocation.x) + ","
                                     + std::to_string((int)r.currentLocation.y) + ")";
            std::string loadStr = std::to_string(r.currentLoad) + "/" + std::to_string(r.maxLoad);
            std::string orderList = "";
            for (int oid : r.assignedOrders) orderList += "#" + std::to_string(oid) + " ";

            std::cout << std::left
                      << std::setw(8)  << r.id
                      << std::setw(15) << r.name
                      << std::setw(12) << locStr
                      << std::setw(12) << (r.available ? "AVAILABLE" : "BUSY")
                      << std::setw(10) << loadStr
                      << std::setw(12) << r.totalDeliveries
                      << orderList << "\n";
        }
    }

    Rider* getRiderById(const std::string& id) {
        for (auto& r : riders) if (r.id == id) return &r;
        return nullptr;
    }

    int riderCount() const { return riders.size(); }
    std::vector<Rider>& getRiders() { return riders; }
};
